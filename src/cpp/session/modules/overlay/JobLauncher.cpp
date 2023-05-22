/*
 * JobLauncher.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "JobLauncher.hpp"

#include <session/SessionModuleContext.hpp>
#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionServerRpc.hpp>
#include <session/jobs/JobsApi.hpp>

#include <core/DistributedEvents.hpp>
#include <core/Exec.hpp>
#include <core/PeriodicCommand.hpp>

#ifndef _WIN32
#include <core/system/PosixGroup.hpp>
#include <core/system/PosixUser.hpp>
#endif

#include <core/Thread.hpp>

#include <r/RExec.hpp>
#include <r/RJson.hpp>
#include <r/RRoutines.hpp>
#include <r/session/RSession.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace session {
namespace modules {
namespace job_launcher {

namespace {

#define kLauncherRSessionTag "rstudio-r-session"

// Maintain a simple cache of workbench jobs that we have seen. This contains
// launcher-specific metadata (and launcher-session jobs) that aren't in the list of
// jobs::Job maintained by the JobsApi. The purpose of this secondary
// cache is to reduce number of calls we make to the job launcher when processing
// status updates. Specifically:
//
// (1) The job launcher sends us updates on all (launcher) jobs, including
//     launcher-based sessions. We need an efficient way to know which of those
//     jobIds represent sessions so we can ignore them. Without this cache we
//     would need to call the launcher to obtain the job metadata for every update
//     to identify sessions.
//
// (2) A completed launcher job's success/failure is determined based on the exitCode.
//     We can see updates for a job saying "Finished" and need to translates those to
//     "Failed" for the JobsApi so the correct state is shown in the UI. Again, to
//     avoid need to fetch job metadata from the launcher on every update, we cache
//     the exitCode.
//
// We blow away this cache and repopulate it, occasionally, in refreshJobs().
//
// An alternative approach would be having the JobsApi also store session jobs,
// with a distinct type (or visibility flag) such that the IDE would know to hide them,
// and to have it store the optional ExitCode.
struct LauncherJob
{
   LauncherJob(bool session) : isSession(session) {}

   bool isSession;
   boost::optional<int> exitCode;
};

std::map<std::string, LauncherJob> s_launcherJobs;
boost::mutex s_mutex;

SEXP invokeServerRpc(const std::string& method, const json::Object& request)
{
   json::Value rpcResult;
   Error error = server_rpc::invokeServerRpc(method, request, &rpcResult);
   if (error)
   {
      r::exec::error(log::errorAsLogEntry(error));
      return R_NilValue;
   }

   // convert result to rpc response
   core::json::JsonRpcResponse response;
   bool success = json::JsonRpcResponse::parse(rpcResult, &response);
   if (!success)
   {
      r::exec::error("Could not parse RPC response");
      return R_NilValue;
   }

   // convert JSON response back to R
   SEXP result = R_NilValue;
   r::sexp::Protect protect;
   result = r::sexp::create(rpcResult, &protect);

   // log an R error if the RPC returns an error
   if (response.error().isObject())
   {
      r::exec::error(response.error().write());
      return R_NilValue;
   }

   return result;
}

void invokeServerRpcAsync(const std::string& method,
                          const json::Object& request,
                          const socket_rpc::RpcResultHandler& onResult,
                          const socket_rpc::RpcErrorHandler& onError)
{
   json::Value rpcResult;
   server_rpc::invokeServerRpcAsync(method, request, onResult, onError);
}

void onRpcError(const Error& error)
{
   LOG_ERROR(error);
}

jobs::JobState stateFromLauncherStatus(const std::string& launcherStatus)
{
   // Note: what launcher calls "job status", RStudio calls "job state"
   if (launcherStatus == "Pending")
      return jobs::JobState::JobIdle;
   if (launcherStatus == "Running")
      return jobs::JobState::JobRunning;
   if (launcherStatus == "Suspended")
      return jobs::JobState::JobIdle;
   if (launcherStatus == "Failed")
      return jobs::JobState::JobFailed;
   if (launcherStatus == "Finished")
      return jobs::JobState::JobSucceeded;
   if (launcherStatus == "Killed")
      return jobs::JobState::JobCancelled;
   if (launcherStatus == "Canceled")
      return jobs::JobState::JobCancelled;

   return jobs::JobState::JobFailed;
}

Error timeFromLauncherField(const json::Object& job,
                            const std::string& param,
                            time_t defaultTime,
                            time_t* pTimeResult)
{
   std::string timeIsoStr;
   Error error = json::getOptionalParam(job, param, std::string(), &timeIsoStr);
   if (error)
      return error;

   if (!timeIsoStr.empty())
   {
      boost::posix_time::ptime utcTime;
      if (!date_time::parseUtcTimeFromIso8601String(timeIsoStr, &utcTime))
      {
         return Error(core::json::errc::ParseError, ERROR_LOCATION);
      }
      *pTimeResult = boost::posix_time::to_time_t(utcTime);
   }
   else
   {
      *pTimeResult = defaultTime;
   }
   return Success();
}

Error addLauncherJob(const json::Object& job,
                     const boost::unique_lock<boost::mutex>& lock)
{
   BOOST_ASSERT(lock.owns_lock());

   // extract data needed to determine if this is a session or ad-hoc job
   std::string id;
   std::vector<std::string> tags;
   Error error = json::readObject(job,
                                  "id", id,
                                  "tags", tags);
   if (error)
      return error;

   bool isSession = std::any_of(tags.cbegin(), tags.cend(),
                                [=](const std::string& tag) {
                                   return tag == kLauncherRSessionTag;
                                });

   // remember if this is a session so we ignore future updates from it
   auto jobItem = s_launcherJobs.emplace(id, isSession).first;
   if (isSession)
      return Success();

   // get rest of data needed to populate Job object
   std::string name;
   std::string cluster;
   std::string status;
   error = json::readObject(job,
                            "name", name,
                            "cluster", cluster,
                            "status", status);

   time_t startTime;
   error = timeFromLauncherField(job, "submissionTime", ::time(0), &startTime);

   time_t endTime = 0;
   jobs::JobState jobState = stateFromLauncherStatus(status);
   if (jobs::Job::completedState(jobState))
   {
      // use the last update time for the job as the completed time
      error = timeFromLauncherField(job, "lastUpdateTime", ::time(0), &endTime);
      if (error)
         return error;
   }

   jobs::JobState state = stateFromLauncherStatus(status);
   if (jobs::Job::completedState(state))
   {
      if (job.find("exitCode") != job.end())
      {
         int exitCode;
         error = json::getOptionalParam(job, "exitCode", -1, &exitCode);
         if (error)
            return error;
         jobItem->second.exitCode = exitCode;
         state = (exitCode == 0) ? jobs::JobSucceeded : jobs::JobFailed;
      }
   }

   jobs::addJob(id,
                startTime, // use startTime as "recorded" time for launcher jobs
                startTime,
                endTime,
                name,
                {}, /*status*/
                {}, /*group*/
                0, /*progress*/
                false, /*confirmTermination*/
                state,
                jobs::JobType::JobTypeLauncher,
                cluster,
                false,/*autoRemove*/
                R_NilValue, /*actions*/
                {}, /*cppActions*/
                false, /*show*/
                false, /*saveOutput*/
                tags);

   return Success();
}

// Get adjusted state of a Job based on the exitCode; i.e. a finished job with
// a non-zero exit code has state changed to "Failed". Has side-effect of
// updating the exitCode for job in s_launcherJobs cache. This code assumes
// the exit code of a completed launcher job isn't going to change "later";
// we cache the first non-empty exit code and use it to avoid additional
// launcher calls.
jobs::JobState adjustJobState(const std::string& jobId,
                              jobs::JobState reportedState,
                              json::Object& job,
                              const boost::unique_lock<boost::mutex>& lock)
{
   BOOST_ASSERT(lock.owns_lock());

   if (!jobs::Job::completedState(reportedState))
   {
      return reportedState;
   }

   auto cachedJob = s_launcherJobs.find(jobId);
   if (cachedJob == s_launcherJobs.end())
   {
      LOG_WARNING_MESSAGE("Unexpected use of adjustJobState (not previously cached)");
      return reportedState;
   }

   auto launcherJob = cachedJob->second;
   if (launcherJob.exitCode == boost::none)
   {
      if (job.isEmpty())
      {
         core::json::Value rpcResult;
         std::string method("/job_launcher_rpc/get_job");
         core::json::JsonRpcRequest request;
         request.method = method;
         request.params.push_back(json::Value(jobId));
         Error error = server_rpc::invokeServerRpc(method, request.toJsonObject(), &rpcResult);
         if (error)
         {
            LOG_ERROR(error);
            return reportedState;
         }
         error = json::readObject(rpcResult.getObject(), "job", job);
         if (error)
         {
            LOG_ERROR(error);
            return reportedState;
         }
      }

      if (job.find("exitCode") != job.end())
      {
         int code;
         Error error = json::getOptionalParam(job, "exitCode", -1, &code);
         if (error)
         {
            LOG_ERROR(error);
            return reportedState;
         }

         // update cache with exit code so we don't have to fetch again
         launcherJob.exitCode = code;
      }
   }

   if (launcherJob.exitCode != boost::none)
      reportedState = (launcherJob.exitCode == 0) ? jobs::JobSucceeded : jobs::JobFailed;

   return reportedState;
}

Error handleJobStatusChange(const std::string& jobId,
                            const std::string& status,
                            json::Object& job)
{
   boost::unique_lock<boost::mutex> lock(s_mutex);

   // see if JobsApi already knows about this jobId
   boost::shared_ptr<jobs::Job> pJob;
   if (jobs::lookupJob(jobId, &pJob))
   {
      jobs::JobState newState = stateFromLauncherStatus(status);

      // adjust the state based on exit code (i.e. non-zero means error)
      newState = adjustJobState(jobId, newState, job, lock);
      jobs::setJobState(pJob, newState);
      return Success();
   }

   auto it = s_launcherJobs.find(jobId);
   if (it == s_launcherJobs.end() || it->second.isSession == false)
   {
      // Job we've never seen...
      // OR a non-session Job we know about but the JobsApi doesn't
      if (job.isEmpty())
      {
         core::json::Value rpcResult;
         std::string method("/job_launcher_rpc/get_job");
         core::json::JsonRpcRequest request;
         request.method = method;
         request.params.push_back(json::Value(jobId));
         Error error = server_rpc::invokeServerRpc(method, request.toJsonObject(), &rpcResult);
         if (error)
            return error;

         error = json::readObject(rpcResult.getObject(), "job", job);
         if (error)
            return error;
      }

      Error error = addLauncherJob(job, lock);
      if (error)
         return error;
   }
   return Success();
}

void handleJobOutput(const std::string& jobId, const std::string& outputType, const std::string& output)
{
   LOCK_MUTEX(s_mutex)
   {
      boost::shared_ptr<jobs::Job> pJob;
      if (!jobs::lookupJob(jobId, &pJob))
      {
         LOG_WARNING_MESSAGE("Received streaming output for an unknown job");
         return;
      }
      pJob->addOutput(output, outputType == "stderr");
   }
   END_LOCK_MUTEX
}

void handleResourceUtilization()
{

}

void onDistributedEvent(const DistributedEvent& event)
{
   switch (event.type())
   {
      case DistEvtLauncherJobStatusChanged:
         {
            std::string jobId;
            std::string status;

            Error error = json::readObject(event.data(), "jobId", jobId, "status", status);
            if (error)
            {
               LOG_ERROR(error);
               return;
            }

            json::Object jobObj;
            error = json::getOptionalParam(event.data(), "job", json::Object(), &jobObj);
            if (error)
            {
               LOG_ERROR(error);
               return;
            }

            error = handleJobStatusChange(jobId, status, jobObj);
            if (error)
               LOG_ERROR(error);
         }
         break;

      case DistEvtLauncherJobOutput:
         {
            std::string jobId;
            std::string outputType;
            std::string output;
            Error error = json::readObject(event.data(),
                                           "jobId", jobId,
                                           "outputType", outputType,
                                           "output", output);
            if (error)
            {
               LOG_ERROR(error);
               return;
            }
            handleJobOutput(jobId, outputType, output);
         }
         break;

      case DistEvtLauncherJobResourceUtilization:
         handleResourceUtilization();
         break;

      default:
         break;
   }
}

void launcherGetJobs(const std::vector<std::string>& statuses,
                     const std::vector<std::string>& fields,
                     const core::socket_rpc::RpcResultHandler& onResult)
{
   std::string method("/job_launcher_rpc/get_jobs");

   json::Value jsonStatuses = json::toJsonArray(statuses);
   json::Value jsonFields = json::toJsonArray(fields);

   core::json::JsonRpcRequest request;
   request.method = method;
   request.kwparams["fields"] = jsonFields;
   request.kwparams["statuses"] = jsonStatuses;

   server_rpc::invokeServerRpcAsync(method, request.toJsonObject(), onResult, onRpcError);
}

// Cache if session determined availability of launcher jobs feature and the result
bool s_confirmedLauncherJobsAvailability = false;
Error s_jobLauncherError = Success();
bool s_launcherJobsAvailable = false;
boost::mutex s_launcherJobsAvailableMutex;
boost::mutex s_launcherJobsErrorMutex;

/**
 * If session has successfully determined availability of launcher jobs feature,
 * sets pAvailable to result of that check and returns true.
 *
 * Otherwise returns false and does not modify pAvailable
 */
bool checkedLauncherJobsAvailability(bool* pAvailable)
{
   LOCK_MUTEX(s_launcherJobsAvailableMutex)
   {
      if (s_confirmedLauncherJobsAvailability)
      {
         *pAvailable = s_launcherJobsAvailable;
         return true;
      }
      else
      {
         return false;
      }
   }
   END_LOCK_MUTEX

   // keep compiler happy
   return false;
}

/**
 * Returns true IFF session successfully checked status of workbench jobs feature and it was
 * determined to be available. Otherwise returns false.
 */
bool launcherJobsFeatureConfirmedAvailable()
{
   bool available = false;
   if (checkedLauncherJobsAvailability(&available))
      return available;
   else
      return false;
}

/**
 * Set the result of a completed launcher-jobs availability check.
 */
void setLauncherJobsAvailability(bool available)
{
   LOCK_MUTEX(s_launcherJobsAvailableMutex)
   {
      s_confirmedLauncherJobsAvailability = true;
      s_launcherJobsAvailable = available;
   }
   END_LOCK_MUTEX
}

/**
 * Set the error for a launcher-jobs availability check
 */
void setLauncherJobsAvailabilityError(Error error)
{
   LOCK_MUTEX(s_launcherJobsErrorMutex)
   {
      s_jobLauncherError = error;
   }
   END_LOCK_MUTEX
}

/**
 * Get the error state for a previous launcher-jobs availability check
 */
Error getLauncherJobsAvailabilityError()
{
   // Defaults to Success()
   // Error otherwise
   return s_jobLauncherError;
}

/**
 * Async check to see if launcher-jobs are enabled and the rsession is able to
 * communicate with the rserver. Minimal error logging since this is intended
 * to be invoked in cases where failure is expected.
 *
 * Caches the result so only one check is needed per-session-execution. The
 * availability of this feature is either an intentional configuration setting
 * that can't be  modified for an already-running session, a misconfiguration of the
 * server's launcher-sessions-callback-address, or networking issues. In any
 * of these cases, once we've completed the initial check we don't need to
 * recheck for an existing rsession process.
 */
void launcherJobsFeatureAvailableAsync(const boost::function<void(bool, Error)>& onCompleted)
{
   bool available = false;
   if (checkedLauncherJobsAvailability(&available))
   {
      onCompleted(available, getLauncherJobsAvailabilityError());
      return;
   }

   auto recordResult = [](bool result, Error error, const boost::function<void(bool, Error)>& onCompleted)
   {
      setLauncherJobsAvailability(result);
      onCompleted(result, error);
   };

   std::string method("/job_launcher_rpc/jobs_feature_available");

   if (!workbenchJobsFeatureDisplayed())
   {
      recordResult(false, Success(), onCompleted);
      return;
   }

   core::json::JsonRpcRequest request;
   request.method = method;
   json::Value rpcResult;

   server_rpc::invokeServerRpcAsync(method, request.toJsonObject(),
      [=](const json::Value& rpcResult)
      {
         // convert result to rpc response
         core::json::JsonRpcResponse response;
         bool success = json::JsonRpcResponse::parse(rpcResult, &response);
         if (!success)
         {
            recordResult(false, Success(), onCompleted);
            return;
         }

         if (response.error().isObject())
         {
            recordResult(false, Success(), onCompleted);
            return;
         }

         if (!response.result().isBool())
         {
            recordResult(false, Success(), onCompleted);
            return;
         }
         bool result = response.result().getBool();

         recordResult(result, Success(), onCompleted);
      },
      [=](const Error& error)
      {
         LOG_ERROR(error);
         // Pass the error up to the caller
         // to let them make decisions about next steps.
         setLauncherJobsAvailabilityError(error);
         recordResult(false, error, onCompleted);
      });
}

void endJobConfigValidationAsync(const json::JsonRpcFunctionContinuation& cont, bool result, Error error)
{
   json::JsonRpcResponse response;
   response.setResult(result);
   cont(error, &response);
}

Error validateJobsConfigAsync(const json::JsonRpcRequest& request,
                              const json::JsonRpcFunctionContinuation& cont)
{
   launcherJobsFeatureAvailableAsync(boost::bind(endJobConfigValidationAsync, cont, _1, _2));
   return Success();
}

/**
 * Returns true if workbench-jobs are enabled and the rsession is able to
 * communicate with the rserver. This is a synchronous call potentially
 * making a network call if job launcher is in-use. Only intended for
 * interactive use from R code.
 */
SEXP rs_launcherJobsFeatureAvailable()
{
   r::sexp::Protect protect;

   bool available = false;
   if (checkedLauncherJobsAvailability(&available))
   {
      return r::sexp::create(available, &protect);
   }

   std::string method("/job_launcher_rpc/jobs_feature_available");

   if (!workbenchJobsFeatureDisplayed())
      return r::sexp::create(false, &protect);

   core::json::JsonRpcRequest request;
   request.method = method;
   json::Value rpcResult;

   Error error = server_rpc::invokeServerRpc(method, request.toJsonObject(), &rpcResult);
   if (error)
   {
      // if we can't communicate with the server at all, assume jobs not enabled
      return r::sexp::create(false, &protect);
   }

   // convert result to rpc response
   core::json::JsonRpcResponse response;
   bool success = json::JsonRpcResponse::parse(rpcResult, &response);
   if (!success)
   {
      return r::sexp::create(false, &protect);
   }

   if (response.error().isObject())
   {
      return r::sexp::create(false, &protect);
   }

   return r::sexp::create(response.result(), &protect);
}

std::string getSessionId()
{
   std::string project = http::util::urlEncode(options().sessionScope().project());
   return project + options().sessionScope().id();
}

void refreshJobs()
{
   // Get full list of jobs for this user from the launcher. Remember which are sessions (or not),
   // and add the non-sessions to the JobsApi.
   std::vector<std::string> statuses;
   std::vector<std::string> fields { "cluster",
                                     "exitCode",
                                     "id",
                                     "lastUpdateTime",
                                     "name",
                                     "status",
                                     "submissionTime",
                                     "tags" };

   launcherGetJobs(statuses, fields,
    [](const json::Value& rpcResult)
    {
       json::Array jobs;
       Error error = json::readObject(rpcResult.getObject(), "jobs", jobs);
       if (error)
       {
          LOG_ERROR(error);
          return;
       }

       boost::unique_lock<boost::mutex> lock(s_mutex);

       // Reset our list; this gets rid of jobs that aged out while the session was running.
       s_launcherJobs.clear();

       for (const auto& jobValue : jobs)
       {
          error = addLauncherJob(jobValue.getObject(), lock);
          if (error)
             LOG_ERROR(error);
       }
    });
}

Error periodicRefreshJobs(const json::JsonRpcRequest& /*request*/,
                          json::JsonRpcResponse* /*pResponse*/)
{
   // Refresh jobs is invoked whenever Jobs tab is selected in the UI.
   // The first time we pre-fetch the full jobs list for this user and
   // prepopulate the jobs tab (and our cache for tracking if a job is
   // ad-hoc or a session). This avoids a flurry of individual launcher
   // calls upon receipt of pre-existing jobs' initial status callbacks.
   //
   // We don't need to do this every time the tab is selected because
   // the list of jobs won't change that quickly, and the code will
   // handle deltas via the status callbacks.
   static PeriodicCommand refresh(boost::posix_time::minutes(10),
         []() {refreshJobs(); return true; });

   refresh.execute();
   return Success();
}

Error resetJobs(const json::JsonRpcRequest& /*request*/,
                json::JsonRpcResponse* /*pResponse*/)
{
   LOCK_MUTEX(s_mutex)
   {
      s_launcherJobs.clear();
      jobs::removeAllWorkbenchJobs();
   }
   END_LOCK_MUTEX

   return Success();
}

#ifndef _WIN32
Error getJobContainerUser(const json::JsonRpcRequest& request,
                          json::JsonRpcResponse* pResponse) // see also rs_launcherJobContainerUser
{
   core::system::User user;
   Error error = core::system::User::getCurrentUser(user);
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   json::Object containerUser;
   containerUser["username"] = user.getUsername();
   containerUser["run_as_user_id"] =  static_cast<int>(user.getUserId());
   containerUser["run_as_group_id"] = static_cast<int>(user.getGroupId());
   containerUser["home_dir"] = user.getHomePath().getAbsolutePath();

   std::vector<core::system::group::Group> groups;
   error = core::system::group::userGroups(user.getUsername(), &groups);
   if (error)
   {
      // could not get user's supplemental groups - we do not consider this a hard error
      // since these are generally not critical, so just log it
      LOG_ERROR_MESSAGE("Cannot get user's supplemental groups for user " + user.getUsername());
      LOG_ERROR(error);
   }
   else
   {
      json::Array supplementalGroups;
      for (const core::system::group::Group& group : groups)
         supplementalGroups.push_back(json::Value(static_cast<int>(group.groupId)));
      containerUser["supplemental_group_ids"] = supplementalGroups;
   }

   pResponse->setResult(containerUser);
   return Success();
}
#endif

SEXP rs_launcherStartStatusStream(SEXP jobIdSEXP)
{
   std::string method("/job_launcher_rpc/start_status_stream");

   core::json::JsonRpcRequest request;
   request.method = method;
   request.params.push_back(json::Value(getSessionId()));
   request.params.push_back(json::Value(r::sexp::safeAsString(jobIdSEXP)));

   return invokeServerRpc(method, request.toJsonObject());
}

SEXP rs_launcherStopStatusStream(SEXP jobIdSEXP)
{
   std::string method("/job_launcher_rpc/stop_status_stream");

   core::json::JsonRpcRequest request;
   request.method = method;
   request.params.push_back(json::Value(getSessionId()));
   request.params.push_back(json::Value(r::sexp::safeAsString(jobIdSEXP)));

   return invokeServerRpc(method, request.toJsonObject());
}

SEXP rs_launcherStreamOutput(SEXP jobIdSEXP, SEXP listeningSEXP)
{
   bool listening = r::sexp::asLogical(listeningSEXP);
   std::string method = listening ? "/job_launcher_rpc/start_output_stream" :
                                    "/job_launcher_rpc/stop_output_stream";

   core::json::JsonRpcRequest request;
   request.method = method;
   request.params.push_back(json::Value(getSessionId()));
   request.params.push_back(json::Value(r::sexp::safeAsString(jobIdSEXP)));

   return invokeServerRpc(method, request.toJsonObject());
}

SEXP rs_launcherStopJob(SEXP sexpId, SEXP sexpForce)
{
   std::string method("/job_launcher_rpc/control_job");

   std::string id = r::sexp::safeAsString(sexpId);
   std::string command = r::sexp::asLogical(sexpForce) ? "kill" : "stop";

   core::json::JsonRpcRequest request;
   request.method = method;
   request.params.push_back(json::Value(id));
   request.params.push_back(json::Value(command));

   return invokeServerRpc(method, request.toJsonObject());
}

#ifndef _WIN32
SEXP rs_launcherJobContainerUser() // see also getJobContainerUser
{
   r::sexp::Protect protect;

   core::system::User user;
   Error error = core::system::User::getCurrentUser(user);
   if (error)
   {
      LOG_ERROR(error);
      return R_NilValue;
   }

   r::sexp::ListBuilder builder(&protect);
   builder.add("uid", static_cast<int>(user.getUserId()));
   builder.add("gid", static_cast<int>(user.getGroupId()));
   builder.add("home", user.getHomePath().getAbsolutePath());

   return r::sexp::create(builder, &protect);
}
#endif

void stopAllStreaming()
{
   // stop all streaming for this session
   r::sexp::Protect protect;
   SEXP jobId = r::sexp::create("*", &protect);
   SEXP listening = r::sexp::create(false, &protect);
   rs_launcherStreamOutput(jobId, listening);
   rs_launcherStopStatusStream(jobId);
}

void onSuspend(const r::session::RSuspendOptions& options, core::Settings*)
{
   if (options.status != EX_CONTINUE &&
       options.status != EX_SUSPEND_RESTART_LAUNCHER_SESSION &&
       launcherJobsFeatureConfirmedAvailable())
   {
      stopAllStreaming();
   }
}

void onResume(const Settings& settings)
{
}

void onShutdown(bool /*terminatedNormally*/)
{
   if (launcherJobsFeatureConfirmedAvailable())
      stopAllStreaming();
}

} // anonymous namespace

bool workbenchJobsFeatureDisplayed()
{
   // check feature limit
   if (!session::options().allowLauncherJobs())
      return false;

   // check session command-line for confirmation of launcher availability
   if (!session::options().getBoolOverlayOption(kLauncherAvailable))
      return false;

   return true;
}

void streamOutput(const std::string& jobId,
                  bool listening)
{
   std::string method = listening ? "/job_launcher_rpc/start_output_stream" :
                                    "/job_launcher_rpc/stop_output_stream";

   core::json::JsonRpcRequest request;
   request.method = method;
   request.params.push_back(json::Value(getSessionId()));
   request.params.push_back(json::Value(jobId));

   return invokeServerRpcAsync(method, request.toJsonObject(), [](const json::Value&){}, onRpcError);
}

Error initialize()
{
   module_context::events().onDistributedEvent.connect(onDistributedEvent);

   RS_REGISTER_CALL_METHOD(rs_launcherJobsFeatureAvailable);
   RS_REGISTER_CALL_METHOD(rs_launcherStartStatusStream);
   RS_REGISTER_CALL_METHOD(rs_launcherStopStatusStream);
   RS_REGISTER_CALL_METHOD(rs_launcherStreamOutput);
   RS_REGISTER_CALL_METHOD(rs_launcherStopJob);

#ifndef _WIN32
   RS_REGISTER_CALL_METHOD(rs_launcherJobContainerUser);
#endif

   module_context::addSuspendHandler(module_context::SuspendHandler(onSuspend, onResume));
   module_context::events().onShutdown.connect(onShutdown);

   using boost::bind;
   ExecBlock initBlock;
   initBlock.addFunctions()
         (bind(module_context::registerRpcMethod, "launcher_jobs_refresh", periodicRefreshJobs))
         (bind(module_context::registerRpcMethod, "launcher_jobs_reset", resetJobs))
         (bind(module_context::registerAsyncRpcMethod, "validate_jobs_config", validateJobsConfigAsync))
        #ifndef _WIN32
         (bind(module_context::registerRpcMethod, "get_job_container_user", getJobContainerUser))
        #endif
         (bind(module_context::sourceModuleRFile, "JobLauncher.R"));
   return initBlock.execute();
}

} // namespace job_launcher
} // namespace modules
} // namespace session
} // namespace rstudio
