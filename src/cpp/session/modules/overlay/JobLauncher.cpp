/*
 * JobLauncher.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <server_core/DistributedEvents.hpp>

#include <session/SessionModuleContext.hpp>
#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionServerRpc.hpp>
#include <session/jobs/JobsApi.hpp>

#include <core/PeriodicCommand.hpp>
#include <core/Thread.hpp>

#include <r/RExec.hpp>
#include <r/RJson.hpp>
#include <r/RRoutines.hpp>
#include <r/session/RSession.hpp>

using namespace rstudio::core;
using namespace rstudio::server_core;

namespace rstudio {
namespace session {
namespace modules {
namespace job_launcher {

namespace {

#define kLauncherRSessionTag "rstudio-r-session"

// Maintain a simple cache of launcher jobs that we have seen. This contains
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
   if (response.error().type() == json::ObjectType)
   {
      r::exec::error(json::write(response.error()));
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
                                  "id", &id,
                                  "tags", &tags);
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
                            "name", &name,
                            "cluster", &cluster,
                            "status", &status);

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
                state,
                jobs::JobType::JobTypeLauncher,
                cluster,
                false,/*autoRemove*/
                R_NilValue, /*actions*/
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
      core::json::Value rpcResult;
      std::string method("/job_launcher_rpc/get_job");
      core::json::JsonRpcRequest request;
      request.method = method;
      request.params.push_back(jobId);
      Error error = server_rpc::invokeServerRpc(method, request.toJsonObject(), &rpcResult);
      if (error)
      {
         LOG_ERROR(error);
         return reportedState;
      }
      json::Object job;
      error = json::readObject(rpcResult.get_obj(), "job", &job);
      if (error)
      {
         LOG_ERROR(error);
         return reportedState;
      }

      if (job.find("exitCode") != job.end())
      {
         int code;
         error = json::getOptionalParam(job, "exitCode", -1, &code);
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

Error handleJobStatusChange(const std::string& jobId, const std::string& status)
{
   boost::unique_lock<boost::mutex> lock(s_mutex);

   // see if JobsApi already knows about this jobId
   boost::shared_ptr<jobs::Job> pJob;
   if (jobs::lookupJob(jobId, &pJob))
   {
      jobs::JobState newState = stateFromLauncherStatus(status);

      // adjust the state based on exit code (i.e. non-zero means error)
      newState = adjustJobState(jobId, newState, lock);
      jobs::setJobState(pJob, newState);
      return Success();
   }

   auto it = s_launcherJobs.find(jobId);
   if (it == s_launcherJobs.end() || it->second.isSession == false)
   {
      // Job we've never seen...
      // OR a non-session Job we know about but the JobsApi doesn't
      core::json::Value rpcResult;
      std::string method("/job_launcher_rpc/get_job");
      core::json::JsonRpcRequest request;
      request.method = method;
      request.params.push_back(jobId);
      Error error = server_rpc::invokeServerRpc(method, request.toJsonObject(), &rpcResult);
      if (error)
         return error;
      json::Object job;
      error = json::readObject(rpcResult.get_obj(), "job", &job);
      if (error)
         return error;

      error = addLauncherJob(job, lock);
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
      pJob->addOutput(output, output == "stderr");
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
            Error error = json::readObject(event.data(), "jobId", &jobId, "status", &status);
            if (error)
            {
               LOG_ERROR(error);
               return;
            }
            error = handleJobStatusChange(jobId, status);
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
                                           "jobId", &jobId,
                                           "outputType", &outputType,
                                           "output", &output);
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

SEXP rs_launcherSubmitJob(
      SEXP argsSEXP,
      SEXP clusterSEXP,
      SEXP commandSEXP,
      SEXP containerSEXP,
      SEXP environmentSEXP,
      SEXP exeSEXP,
      SEXP hostSEXP,
      SEXP nameSEXP,
      SEXP stderrFileSEXP,
      SEXP stdinSEXP,
      SEXP stdoutFileSEXP,
      SEXP tagsSEXP,
      SEXP userSEXP,
      SEXP workingDirectorySEXP)
{
   std::string method("/job_launcher_rpc/submit_job");

   json::Object jobObj;

   json::Value args;
   Error error = r::json::jsonValueFromVector(argsSEXP, &args);
   if (error)
   {
      r::exec::error(log::errorAsLogEntry(error));
      return R_NilValue;
   }
   jobObj["args"] = args;

   jobObj["cluster"] = r::sexp::safeAsString(clusterSEXP);
   jobObj["command"] = r::sexp::safeAsString(commandSEXP);

   if (!r::sexp::isNull(containerSEXP))
   {
      // TODO (gary): look at using .rs.scalar(foo) to get foo instead of [foo]
      //
      // I couldn't find a direct way to get the named R list in containerSEXP
      // into a JSON object; the ways I tried caused the JSON's objects members
      // to be arrays, e.g.
      //     { "image" : [ "some image" ] }
      //          instead of just
      //     { "image" : "some image" }
      // There almost certainly is a way...
      json::Object containerObj;
      SEXP imageSEXP;
      error = r::sexp::getNamedListSEXP(containerSEXP, "image", &imageSEXP);
      if (error)
      {
         r::exec::error(log::errorAsLogEntry(error));
         return R_NilValue;
      }
      containerObj["image"] = r::sexp::safeAsString(imageSEXP);

      SEXP runAsUserIdSEXP;
      error = r::sexp::getNamedListSEXP(containerSEXP, "runAsUserId", &runAsUserIdSEXP);
      if (error)
      {
         r::exec::error(log::errorAsLogEntry(error));
         return R_NilValue;
      }
      if (!r::sexp::isNull(runAsUserIdSEXP))
         containerObj["runAsUserId"] = r::sexp::asInteger(runAsUserIdSEXP);

      SEXP runAsGroupIdSEXP;
      error = r::sexp::getNamedListSEXP(containerSEXP, "runAsGroupId", &runAsGroupIdSEXP);
      if (error)
      {
         r::exec::error(log::errorAsLogEntry(error));
         return R_NilValue;
      }
      if (!r::sexp::isNull(runAsGroupIdSEXP))
         containerObj["runAsGroupId"] = r::sexp::asInteger(runAsGroupIdSEXP);

      jobObj["container"] = containerObj;
   }

   if (!r::sexp::isNull(environmentSEXP))
   {
      // expect a vector of named strings, convert it to a JSON array
      // of objects with name and value fields:
      //    [{"name":"foo", "value":"bar"} , ...]

      // get the names/values into parallel string vectors
      std::vector<std::string> envNames;
      std::vector<std::string> envValues;
      error = r::sexp::getNames(environmentSEXP, &envNames);
      if (error)
      {
         r::exec::error(log::errorAsLogEntry(error));
         return R_NilValue;
      }
      if (!r::sexp::fillVectorString(environmentSEXP, &envValues))
      {
         r::exec::error("unable to determine 'environment' values");
         return R_NilValue;
      }
      if (envNames.size() != envValues.size())
      {
         r::exec::error("'environment' values must all be named");
         return R_NilValue;
      }

      // build the JSON array of environment objects and add to array
      json::Array envArray;
      for (size_t i = 0; i < envNames.size(); i++)
      {
         json::Object environmentObj;
         environmentObj["name"] = envNames[i];
         environmentObj["value"] = envValues[i];
         envArray.push_back(environmentObj);
      }
      jobObj["environment"] = envArray;
   }

   jobObj["exe"] = r::sexp::safeAsString(exeSEXP);
   jobObj["host"] = r::sexp::safeAsString(hostSEXP);
   jobObj["name"] = r::sexp::safeAsString(nameSEXP);
   jobObj["stderrFile"] = r::sexp::safeAsString(stderrFileSEXP);
   jobObj["stdin"] = r::sexp::safeAsString(stdinSEXP);
   jobObj["stdoutFile"] = r::sexp::safeAsString(stdoutFileSEXP);

   json::Value tags;
   error = r::json::jsonValueFromVector(tagsSEXP, &tags);
   if (error)
   {
      r::exec::error(log::errorAsLogEntry(error));
      return R_NilValue;
   }
   jobObj["tags"] = tags;

   jobObj["user"] = r::sexp::safeAsString(userSEXP);
   jobObj["workingDirectory"] = r::sexp::safeAsString(workingDirectorySEXP);

   core::json::JsonRpcRequest request;
   request.method = method;
   request.params.push_back(jobObj);

   return invokeServerRpc(method, request.toJsonObject());
}

void launcherGetJobs(const std::vector<std::string>& statuses,
                     const std::vector<std::string>& fields,
                     const server_core::socket_rpc::RpcResultHandler& onResult)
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

SEXP rs_launcherGetJobs(SEXP statusesSEXP, SEXP fieldsSEXP)
{
   std::string method("/job_launcher_rpc/get_jobs");

   json::Value statuses;
   Error error = r::json::jsonValueFromVector(statusesSEXP, &statuses);
   if (error)
   {
      r::exec::error(log::errorAsLogEntry(error));
      return R_NilValue;
   }

   json::Value fields;
   error = r::json::jsonValueFromVector(fieldsSEXP, &fields);
   if (error)
   {
      r::exec::error(log::errorAsLogEntry(error));
      return R_NilValue;
   }

   core::json::JsonRpcRequest request;
   request.method = method;
   request.kwparams["fields"] = fields;
   request.kwparams["statuses"] = statuses;

   return invokeServerRpc(method, request.toJsonObject());
}

SEXP rs_launcherGetSessions(SEXP statusesSEXP, SEXP fieldsSEXP, SEXP userSEXP)
{
   std::string method("/job_launcher_rpc/get_sessions");

   json::Value statuses;
   Error error = r::json::jsonValueFromVector(statusesSEXP, &statuses);
   if (error)
   {
      r::exec::error(log::errorAsLogEntry(error));
      return R_NilValue;
   }

   json::Value fields;
   error = r::json::jsonValueFromVector(fieldsSEXP, &fields);
   if (error)
   {
      r::exec::error(log::errorAsLogEntry(error));
      return R_NilValue;
   }

   core::json::JsonRpcRequest request;
   request.method = method;
   request.params.push_back(statuses);
   request.params.push_back(fields);
   request.params.push_back(r::sexp::safeAsString(userSEXP));

   return invokeServerRpc(method, request.toJsonObject());
}

SEXP rs_launcherJobsFeatureAvailable()
{
   std::string method("/job_launcher_rpc/jobs_feature_available");
   r::sexp::Protect protect;

   if (session::options().getBoolOverlayOption(kSessionLauncherJobsDisabled))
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

   if (response.error().type() == json::ObjectType)
   {
      return r::sexp::create(false, &protect);
   }

   return r::sexp::create(response.result(), &protect);
}

std::string getSessionId()
{
   std::string project = http::util::urlEncode(options().sessionScope().projectId().asString());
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
       Error error = json::readObject(rpcResult.get_obj(), "jobs", &jobs);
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
          error = addLauncherJob(jobValue.get_obj(), lock);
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

SEXP rs_launcherStartStatusStream(SEXP jobIdSEXP)
{
   std::string method("/job_launcher_rpc/start_status_stream");

   core::json::JsonRpcRequest request;
   request.method = method;
   request.params.push_back(getSessionId());
   request.params.push_back(r::sexp::safeAsString(jobIdSEXP));

   return invokeServerRpc(method, request.toJsonObject());
}

Error startStatusStream(const json::JsonRpcRequest& request,
                        json::JsonRpcResponse* /*pResponse*/)
{
   std::string method("/job_launcher_rpc/start_status_stream");

   std::string jobId;
   Error error = json::readParam(request.params, 0, &jobId);
   if (error)
      return error;

   core::json::JsonRpcRequest req;
   req.method = method;
   req.params.push_back(getSessionId());
   req.params.push_back(jobId);

   invokeServerRpcAsync(method, req.toJsonObject(), [](const json::Value&){}, onRpcError);
   return Success();
}

SEXP rs_launcherStopStatusStream(SEXP jobIdSEXP)
{
   std::string method("/job_launcher_rpc/stop_status_stream");

   core::json::JsonRpcRequest request;
   request.method = method;
   request.params.push_back(getSessionId());
   request.params.push_back(r::sexp::safeAsString(jobIdSEXP));

   return invokeServerRpc(method, request.toJsonObject());
}

Error stopStatusStream(const json::JsonRpcRequest& request,
                       json::JsonRpcResponse* /*pResponse*/)
{
   std::string method("/job_launcher_rpc/stop_status_stream");

   std::string jobId;
   Error error = json::readParam(request.params, 0, &jobId);
   if (error)
      return error;

   core::json::JsonRpcRequest req;
   req.method = method;
   req.params.push_back(getSessionId());
   req.params.push_back(jobId);

   invokeServerRpcAsync(method, req.toJsonObject(), [](const json::Value&){}, onRpcError);
   return Success();
}

SEXP rs_launcherStreamOutput(SEXP jobIdSEXP, SEXP listeningSEXP)
{
   bool listening = r::sexp::asLogical(listeningSEXP);
   std::string method = listening ? "/job_launcher_rpc/start_output_stream" :
                                    "/job_launcher_rpc/stop_output_stream";

   core::json::JsonRpcRequest request;
   request.method = method;
   request.params.push_back(getSessionId());
   request.params.push_back(r::sexp::safeAsString(jobIdSEXP));

   return invokeServerRpc(method, request.toJsonObject());
}

Error stopJob(const json::JsonRpcRequest& request, json::JsonRpcResponse* pResponse)
{
   std::string method("/job_launcher_rpc/control_job");

   std::string jobId;
   bool kill;
   Error error = json::readParams(request.params,
                                 &jobId,
                                 &kill);
   if (error)
      return error;

   std::string command = kill ? "kill" : "stop";

   core::json::JsonRpcRequest req;
   req.method = method;
   req.params.push_back(jobId);
   req.params.push_back(command);

   invokeServerRpcAsync(method, req.toJsonObject(), [](const json::Value&){}, onRpcError);
   return Success();
}

SEXP rs_launcherStopJob(SEXP sexpId, SEXP sexpForce)
{
   std::string method("/job_launcher_rpc/control_job");

   std::string id = r::sexp::safeAsString(sexpId);
   std::string command = r::sexp::asLogical(sexpForce) ? "kill" : "stop";

   core::json::JsonRpcRequest request;
   request.method = method;
   request.params.push_back(id);
   request.params.push_back(command);

   return invokeServerRpc(method, request.toJsonObject());
}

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
   if (options.status != EX_CONTINUE && launcherJobsEnabled())
      stopAllStreaming();
}

void onResume(const Settings& settings)
{
}

void onShutdown(bool /*terminatedNormally*/)
{
   if (launcherJobsEnabled())
      stopAllStreaming();
}

} // anonymous namespace

bool launcherJobsEnabled()
{
   return r::sexp::asLogical(rs_launcherJobsFeatureAvailable());
}

void streamOutput(const std::string& jobId,
                  bool listening)
{
   std::string method = listening ? "/job_launcher_rpc/start_output_stream" :
                                    "/job_launcher_rpc/stop_output_stream";

   core::json::JsonRpcRequest request;
   request.method = method;
   request.params.push_back(getSessionId());
   request.params.push_back(jobId);

   return invokeServerRpcAsync(method, request.toJsonObject(), [](const json::Value&){}, onRpcError);
}

Error initialize()
{
   module_context::events().onDistributedEvent.connect(onDistributedEvent);

   RS_REGISTER_CALL_METHOD(rs_launcherSubmitJob);
   RS_REGISTER_CALL_METHOD(rs_launcherGetJobs);
   RS_REGISTER_CALL_METHOD(rs_launcherGetSessions);
   RS_REGISTER_CALL_METHOD(rs_launcherJobsFeatureAvailable);
   RS_REGISTER_CALL_METHOD(rs_launcherStartStatusStream);
   RS_REGISTER_CALL_METHOD(rs_launcherStopStatusStream);
   RS_REGISTER_CALL_METHOD(rs_launcherStreamOutput);
   RS_REGISTER_CALL_METHOD(rs_launcherStopJob);

   module_context::addSuspendHandler(module_context::SuspendHandler(onSuspend, onResume));
   module_context::events().onShutdown.connect(onShutdown);

   using boost::bind;
   ExecBlock initBlock;
   initBlock.addFunctions()
         (bind(module_context::registerRpcMethod, "launcher_jobs_start_status_stream", startStatusStream))
         (bind(module_context::registerRpcMethod, "launcher_jobs_stop_status_stream", stopStatusStream))
         (bind(module_context::registerRpcMethod, "launcher_jobs_refresh", periodicRefreshJobs))
         (bind(module_context::registerRpcMethod, "launcher_jobs_stop_job", stopJob))
         (bind(module_context::sourceModuleRFile, "JobLauncher.R"));
   return initBlock.execute();
}

} // namespace job_launcher
} // namespace modules
} // namespace session
} // namespace rstudio
