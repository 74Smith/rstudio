/*
 * LauncherLoadBalancer.cpp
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

#include "LauncherLoadBalancer.hpp"

#include <atomic>

#include <core/ExponentialBackoff.hpp>
#include <core/http/URL.hpp>
#include <core/FileSerializer.hpp>
#include <core/Log.hpp>
#include <core/system/Crypto.hpp>
#include <core/r_util/RActiveSessions.hpp>

#include <server_core/launcher/LauncherConstants.hpp>
#include <server_core/AuditDatabase.hpp>
#include <server_core/FileReader.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/SafeConvert.hpp>

#include <server/DBSessionStoragePolicy.hpp>
#include <server/DBActiveSessionStorage.hpp>
#include <server/load_balancer/Config.hpp>
#include <server/ServerObject.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/session/ServerSessionProxyOverlay.hpp>
#include <server/session/SessionRefreshTokenManager.hpp>

#include "../workbench-api/WorkbenchApi.hpp"

#include <../audited_jobs/AuditDetailsStore.hpp>
#include <../audited_jobs/ServerAuditedJobs.hpp>

#include "LoadBalancer.hpp"
#include "../ServerJobLauncher.hpp"
#include <../ServerMetrics.hpp>


using namespace rstudio::core;
using namespace rstudio::server;
using namespace rstudio::server::audited_jobs;

namespace rstudio {
namespace server {
namespace load_balancer {

using ExecutorWorkGuard = boost::asio::executor_work_guard<boost::asio::io_context::executor_type>;
class ServerAuditedJobsConfig : public IAuditedJobsConfig
{
public:
   bool isEnabled() const override
   {
      return getServerBoolOption(kAuditedJobs);
   }

   std::string getPrivateKeyPath() const override
   {
      return getServerStringOption(kAuditedJobsPrivateKeyPath);
   }
};

namespace {

std::string s_auditedJobsKey;

const int kTimeoutSeconds = 30;

void syncLoadBalancerState()
{
   auto syncState = [](ExponentialBackoffPtr pBackoff)
   {
      auto onError = [=](const Error&)
      {
         // keep retrying on error
         if (!pBackoff->next())
            LOG_INFO_MESSAGE("Could not resync Launcher load balancer node state after Launcher connection error");
      };
      auto onSuccess = []() {};

      syncLauncherLoadBalancerNodeState(onSuccess, onError);
   };

   // since this synchronization is best effort, we do not retry indefinitely
   ExponentialBackoffPtr pBackoff =
         boost::make_shared<ExponentialBackoff>(server::server()->ioContext(),
                                                boost::posix_time::milliseconds(100),
                                                boost::posix_time::milliseconds(5000),
                                                30,
                                                syncState);
   pBackoff->next();
}

// Delete the token from all tables in the database. This is a quick fix to tie us over until
//  "proper" token revocation gets implemented
void removeSessionTokenForJob(const rstudio_boost::shared_ptr<rstudio::job_launcher::impls::Job>& job)
{
   auto iter = std::find_if(job->tags.begin(), job->tags.end(),
   [](const std::string& tag)
   {
      return tag.find(kPwbJobUuidTag) == 0;
   });
   if (iter != job->tags.end())
   {
      std::string tag = *iter;
      size_t colonPos = tag.find(':');
      if (colonPos != std::string::npos && colonPos + 1 < tag.length())
      {
         std::string uuid = tag.substr(colonPos + 1);
         auto result = server::session::rpc_refresh::sessionRefreshTokenManager().deleteTokensForJobUuid(uuid);
         if (!result)
            LOG_ERROR_MESSAGE("Failed to delete refresh token for Job UUID " + uuid + ": " + result.error().asString());
         else
            LOG_DEBUG_MESSAGE("Deleted refresh token for Job UUID " + uuid + " because of terminal job status: " + job->status);
      }
   }
}

void handleAuditJobStatusMessage(const rstudio_boost::shared_ptr<rstudio::job_launcher::impls::Job>& job)
{
   // Local sanity check
   std::string isAuditJobTag = std::string(kAuditedJobTag) + ":true";
   if (!job->hasTag(isAuditJobTag))
   {
      return;
   }

   // We are only going to handle finished audited jobs
   if (job->status != "Finished")
   {
      return;
   }

   // Check if the audited_job record has already been completed
   core::Result<boost::optional<AuditedJob>> auditedJobResult = auditedJobStore().getJobByLauncherJobId(job->id);
   if (!auditedJobResult)
   {
      Error error = auditedJobResult.error();
      error.addProperty("description", "Error retrieving job " + job->id);
      LOG_ERROR(error);
      return;
   }

   boost::optional<AuditedJob> maybeAuditedJob = auditedJobResult.value();
   if (!maybeAuditedJob)
   {
      LOG_ERROR_MESSAGE("Audited job " + job->id + " not found in audited jobs table.");
      return;
   }

   AuditedJob auditedJob = maybeAuditedJob.value();
   if (auditedJob.status == audited_jobs::AuditedJobStatus::COMPLETED)
   {
      LOG_DEBUG_MESSAGE("Job " + job->id + " has already been completed skipping message.");
      return;
   }

   const std::string storagePath = rstudio::server::audited_jobs::getDefaultJobAuditDetailsPath(auditedJob.id);
   const std::string finalJobState = job->toJson().write();
   
   // If there's an error between  starting to process the job and updating the job state to completed we report the error but
   // don't stop processing the rest of the data and marking the data collection as completed.
   // This is done for two main reasons,
   // 1. It allows for a more graceful failure - the job output + signing are just parts of th audited jobs date. So we collect as
   //    much as we can without error.
   // 2. There's no retry mechanism for jobs that fail to process.

   // This could be handled by multiple workbench instances so we use optimistic locking here to avoid simultaneous updates
   core::Result<AuditedJob> auditedJobUpdateResult = auditedJobStore().processJob(auditedJob.id, finalJobState);
   if (!auditedJobUpdateResult)
   {
      Error error = auditedJobUpdateResult.error();
      if (error.getProperty("already_locked") == "true")
      {
         LOG_DEBUG_MESSAGE("Job " + job->id + " already locked by another instance.");
         return;
      }
      
      error.addProperty("description", "Could not update job " + job->id + " to processed state");
      LOG_ERROR(error);
      return;
   }

   // Setup synchronization for waiting on async completion
   boost::mutex completionMutex;
   boost::condition_variable completionCV;
   bool operationCompleted = false;
   Error fetchOutputError;
   std::string jobOutput = "";
   int logCount = 0;
   
   // If the launcher client reads data for longer than kTimeoutSeconds, we want a way to signal that this
   // function has already exited, taking all its variables (captured by reference in the lambdas) out of scope.
   // We use this to prevent attempts to use dangling references in the lambdas.
   auto timedOut = boost::make_shared<std::atomic<bool>>(false);
   
   int maxLogCount = getServerIntOption(kAuditedJobsLogLimit, 300);

   const std::string jobIdCapture = job->id;
   auto handleGetJobOutputCompleted = [timedOut, &completionMutex, &completionCV, &operationCompleted, &logCount, &jobOutput, &maxLogCount, &jobIdCapture](const json::Object& outputObj) -> bool
   {
      // Check if we've already timed out - if so, don't proceed becase it means we're holding onto variable references that are no longer valid
      if (timedOut->load()) {
         return false;
      }

      LOG_DEBUG_MESSAGE("Received job output for " + outputObj.write());

      if (outputObj.isEmpty())
      {
         boost::lock_guard<boost::mutex> lock(completionMutex);
         operationCompleted = true;
         completionCV.notify_one();
         return false;
      }

      // Parse the output and outputType from the JSON object
      std::string output;
      std::string outputType;
      Error parseError = json::readObject(outputObj, 
                                       "output", output,
                                       "outputType", outputType);
      
      if (parseError)
      {
         parseError.addProperty("description", "Could not parse job output for job " + jobIdCapture + " - " + parseError.getMessage());
         parseError.addProperty("output", outputObj.write());
         LOG_ERROR(parseError);
         boost::lock_guard<boost::mutex> lock(completionMutex);
         operationCompleted = true;
         completionCV.notify_one();
         return false;
      }
      
      // Count lines in the actual output content - each newline represents one line
      int lineCount = std::count(output.begin(), output.end(), '\n');
      if (logCount + lineCount > maxLogCount)
      {
         LOG_WARNING_MESSAGE("Job output for " + jobIdCapture + " exceeds log limit of " + safe_convert::numberToString(maxLogCount) + " lines. Truncating.");
         auto truncatedOutput = truncateJobOutput(output, maxLogCount, logCount);
         json::Object truncatedOutputObj;
         truncatedOutputObj["outputType"] = outputType;
         truncatedOutputObj["output"] = truncatedOutput;
         jobOutput += truncatedOutputObj.write() + "\n";
         boost::lock_guard<boost::mutex> lock(completionMutex);
         operationCompleted = true;
         completionCV.notify_one();
         return false;
      }
      else
      {
         // not done, save this output and continue
         logCount += lineCount;
         jobOutput += outputObj.write() + "\n";
         return true;
      }
   };

   auto handleGetJobOutputError = [timedOut, &completionMutex, &completionCV, &operationCompleted, &fetchOutputError](const Error& error) -> void
   {
      // Check if we've already timed out - if so, don't proceed becase it means we're holding onto variable references that are no longer valid
      if (timedOut->load()) {
         return;
      }

      fetchOutputError = error;
      LOG_ERROR(error);
      boost::lock_guard<boost::mutex> lock(completionMutex);
      operationCompleted = true;
      completionCV.notify_one();
   };

   job_launcher::launcherClient()->getJobOutput(job->id, options().serverUser(), handleGetJobOutputCompleted, handleGetJobOutputError);

   // Wait for completion with timeout
   boost::unique_lock<boost::mutex> lock(completionMutex);
   bool success = completionCV.wait_for(lock, boost::chrono::seconds(kTimeoutSeconds), [&operationCompleted]{ return operationCompleted; });
   
   if (!success)
   {
      LOG_WARNING_MESSAGE("Reading AuditJob Output timed out after " + safe_convert::numberToString(kTimeoutSeconds) + " seconds");

      // Alert the lambdas that we are timed out and they should not proceed to process input
      timedOut->store(true);

      // We don't return here because we can still sign and store the output (if any) that we've recieved up to this point
   }

   std::string jobOutputSignature = "";
   if (fetchOutputError)
   {
      fetchOutputError.addProperty("description", "Could not fetch job output for job " + job->id);
      LOG_ERROR(fetchOutputError);
   }
   else
   {
      if (!s_auditedJobsKey.empty())
      {
         Error error = rstudio::core::system::crypto::rsaSign(jobOutput, s_auditedJobsKey, &jobOutputSignature);
         if (error)
         {
            error.addProperty("description", "Could not sign job output for job " + job->id);
            LOG_ERROR(error);
         }
      }
      else
         LOG_ERROR_MESSAGE("Not signing audited jobs - no key has been initialized");
   }
   
   AuditDetails auditDetails {jobOutput, jobOutputSignature, "", ""};
   Error error = storeAuditDetails(storagePath, auditDetails);
   if (error)
   {
      error.addProperty("description", "Could not store audit details for job " + job->id);
      LOG_ERROR(error);
   }

   auditedJobUpdateResult = auditedJobStore().completeJob(auditedJob.id);
   if (!auditedJobUpdateResult)
   {
      error.addProperty("description", "Could not mark job " + job->id + " as completed");
      LOG_ERROR(error);
      return;
   }
}

void checkForRunningSession(const std::string& jobId, const std::string& sessionId, const std::string& username, int retryCount);
void recordTerminatedJob(const rstudio_boost::shared_ptr<rstudio::job_launcher::impls::Job>& job, const std::string& sessionId);

void checkSessionJobState(const std::string& jobId, const std::string& sessionId, const std::string& username, int retryCount)
{
   auto whichCompletionHandler = [=](const rstudio_boost::shared_ptr<rstudio::job_launcher::impls::Job>& job) -> void
   {
       if (job->status == rstudio::job_launcher::impls::Job::Status::Running)
       {
           // We'll retry at once in case the session just timed out - then resort to a polling handler to clean these sessions up
           if (retryCount < 1)
              checkForRunningSession(jobId, sessionId, username, retryCount+1);
       }
       else if ( rstudio::job_launcher::impls::Job::Status::isTerminal(job->status) )
       {
           LOG_DEBUG_MESSAGE("Found terminal job - recording a terminated job");
           recordTerminatedJob(job, sessionId);
       }
   };

   auto errorHandler = [](const core::Error& error) -> void
   {
      core::Error newError = error;
      newError.addProperty("description", "Error trying to lookup job state");
      LOG_ERROR(newError);
   };

   job_launcher::launcherClient()->getJobState(jobId, {}, options().serverUser(), whichCompletionHandler, errorHandler);
}

std::string getJobDebugInfo(const session_proxy::overlay::SessionJobInfo& jobInfo)
{
   std::string result; 

   bool first = true;
   for (auto endpoint : jobInfo.endpoints) 
   {
      if (!first)
         result += ", ";
      result += core::http::URL::formatHostPort(endpoint.host, endpoint.port);
      first = false;
   }
   return result;
}

void checkForRunningSession(const std::string& jobId, const std::string& sessionId, const std::string& username, int retryCount)
{
   // Go get the session's ip address and port... if successful, this will cache it and set it to running in the database
   session_proxy::overlay::getLauncherSessionJobInfo(sessionId, username,
         [=](const session_proxy::overlay::SessionJobInfo& jobInfo, const bool cachedJobInfo)
         {
            size_t numRunningRows = 0;
            std::vector<std::string> prevStates = { core::r_util::kActivityStateLaunching, core::r_util::kActivityStatePending, core::r_util::kActivityStateStarting};

            Error error = storage::recordSessionStateChange(sessionId, username, 
                                                           core::r_util::kActivityStateRunning,   // new state
                                                           prevStates,
                                                           &numRunningRows);
            if (!numRunningRows)
               LOG_DEBUG_MESSAGE("No rows updated for session activity_state running: " + sessionId + ":" + username + " with state: " +
                                 storage::getSessionActivityState(sessionId, username));
            else
               LOG_DEBUG_MESSAGE("Session: " + sessionId + ":" + username + " editor: " + jobInfo.editor + " activity_state is now running with addrs: " + getJobDebugInfo(jobInfo));

            // RStudio is the only IDE that right now updates the 'running' property to 1 so for the others, do it here
            if (jobInfo.editor != kWorkbenchRStudio)
            {
               core::system::User user;
               core::Error error = core::system::getUserFromUsername(username, user);
               if (error)
                  LOG_ERROR(error);
               else
               {
                  storage::DBActiveSessionStorage sessionStore(sessionId, user);
                  sessionStore.writeProperty("running", "1");
               }
            }

            // Notify any user homepage model requests that are waiting
            api::handleUserJobStatusEvent(username);
         },
         [=](const core::Error& error)
         {
            if (error.getCode() == rstudio::job_launcher::client::errc::JobFinished)
            {
               LOG_DEBUG_MESSAGE("Session's job finished before it hit running state: " + username + ":" + sessionId +
                                 " now in state: " + storage::getSessionActivityState(sessionId, username));
            }
            else
            {
               core::Error newError = error;
               newError.addProperty("description", "Error retrieving job network info for running job");
               newError.addProperty("sessionId", sessionId);
               newError.addProperty("username", username);
               LOG_ERROR(newError);
               if (retryCount < 1)
                  checkSessionJobState(jobId, sessionId, username, retryCount);
            }
         }, "job status change to running");
}

void recordTerminatedJob(const rstudio_boost::shared_ptr<rstudio::job_launcher::impls::Job>& job, const std::string& sessionId)
{
   int exitCode = 0;
   bool noExitCode = false;
   if( !job->exitCode.has_value() )
   {
      exitCode = -1;
      noExitCode = true;
   }
   else
   {
      exitCode = job->exitCode.value();
   }

   bool rowDeleted = false;
   core::Error error = storage::recordSessionTerminated(sessionId, job->user, job->id, job->status, exitCode, noExitCode, &rowDeleted);
   if (error)
   {
      error.addProperty("description", "Error trying to record activity_state for terminated job");
      error.addProperty("user", job->user);
      error.addProperty("sessionId", sessionId);
      LOG_ERROR(error);
   }
   else if (rowDeleted)
   {
      boost::optional<std::string> editor = job->getEditor();
      if (editor.has_value())
      {
         // Terminal job is expected to have an exit code
         if (noExitCode)
         {
            LOG_DEBUG_MESSAGE("Terminal job " + job->id + " reported without an exit code. This will appear in the audit db as -1.");
         }
         metrics::sessionExit(editor.value(), job->status);
      }
      else
      {
         LOG_DEBUG_MESSAGE("Unable to get editor from job tags for job: " + job->id + ". Skipping prometheus metrics for session exit.");
      }
   }
}

void handleSessionStatusMessage(const rstudio_boost::shared_ptr<rstudio::job_launcher::impls::Job>& job)
{
   std::string fullSessionId;
   core::Error error = job_launcher::getSessionIdFromJob(job, &fullSessionId);
   if( error )
   {
      LOG_DEBUG_MESSAGE("Could not record session state to db for session with job Id " + job->id + 
         "- could not get session id from job: " + error.getMessage());
      return;
   }

   // Use the last 8 chars of the session id, which is the actual session id and not all the concat ids
   if( fullSessionId.size() < 21)
   {
      LOG_DEBUG_MESSAGE("Could not record session state to db for session with job Id " + job->id + 
         "- session id is not at least 8 characters: " + fullSessionId);
      return;
   }
   std::string sessionId = fullSessionId.substr(fullSessionId.size() - 8);

   // No changes to record
   std::string cachedJobStatus = job_launcher::getSessionJobStatus(sessionId);
   if (!cachedJobStatus.empty() && cachedJobStatus == job->status)
      return;

   job_launcher::updateSessionJobStatus(sessionId, cachedJobStatus);

   using namespace storage;
   size_t numAffectedRows = 0;

   std::string username = job->user;

   // Be aware that these status change messages are coming in on different threads from one another whenever they are received
   // Code may be executing part way through the update for one state when it starts executing the code to update a state that
   // came in afterward. It is completely possible for statements to arrive to the database out of order, so the statements themselves
   // must handle that. "Transition to state" -> "Transition complete" -> "Transition to next state" is not synchronized between processes.
   if (job->status == rstudio::job_launcher::impls::Job::Status::Pending)
   {
      std::vector<std::string> prevState = { core::r_util::kActivityStateLaunching };
      error = storage::recordSessionStateChange(sessionId, username,
                                                core::r_util::kActivityStatePending,
                                                prevState, // update only from this previous state
                                                &numAffectedRows);
      if (error)
         LOG_DEBUG_MESSAGE("Could not record session pending state for: " + sessionId + ":" + username + " jobId: " + job->id + ": " + error.asString()); 
      else if (numAffectedRows == 0)
         LOG_DEBUG_MESSAGE("Did not update session pending status row for " + sessionId + ":" + username + " jobId: " + job->id);
      else
         LOG_DEBUG_MESSAGE("Session: " + sessionId + ":" + username + " activity_state now pending");
   }
   else if (job->status == rstudio::job_launcher::impls::Job::Status::Running)
   {
      size_t numStartingRows = 0;

      // Advance activity state from launching/pending/resuming -> starting
      std::vector<std::string> prevStates = { core::r_util::kActivityStateLaunching, core::r_util::kActivityStatePending, core::r_util::kActivityStateResuming };

      error = storage::recordSessionStateChange(sessionId, username,
                                                core::r_util::kActivityStateStarting,
                                                prevStates, // previous states
                                                &numStartingRows);
      if (error)
      {
         LOG_DEBUG_MESSAGE("Error updating activity_state to starting for running job: " + sessionId + ":" + username + " " + error.getMessage());
      }
      else if (!numStartingRows)
         LOG_DEBUG_MESSAGE("Job running but launching/pending/resuming state not found for session: " + username + ":" + sessionId + " current state: " + storage::getSessionActivityState(sessionId, username));
      else
      {
         // Only do this on the node that updated the state so we avoid redundant calls to the job launcher for the output stream
         LOG_DEBUG_MESSAGE("Session: " + sessionId + ":" + job->user + " activity_state is now starting");
         checkForRunningSession(job->id, sessionId, username, 0);
       }
   }
   else if ( rstudio::job_launcher::impls::Job::Status::isTerminal(job->status) )
   {
      recordTerminatedJob(job, sessionId);

      // remove cached job info since this job is no longer running
      job_launcher::removeSessionCaches(sessionId, username);
   }
}

void handleJobStatusMessage(const json::Object& jobStatusMessage)
{
   if (jobStatusMessage.isEmpty())
   {
      LOG_DEBUG_MESSAGE("Job status message is empty");
      return;
   }

   std::string jobId;
   core::Error error = json::getOptionalParam(jobStatusMessage, "id", std::string(), &jobId);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   auto whichCompletionHandler = [](const rstudio_boost::shared_ptr<rstudio::job_launcher::impls::Job>& job) -> void
   {
      const std::string tagIsAuditedJob = std::string(kAuditedJobTag) + ":true";
      if (job->hasTag(tagIsAuditedJob))
      {
         handleAuditJobStatusMessage(job);
      }
      else if (job->hasTag(kLauncherRSessionTag))
      {
         LOG_DEBUG_MESSAGE("Handling session status message");
         handleSessionStatusMessage(job);
         LOG_DEBUG_MESSAGE("Done handling session status message");
      }

      if ( rstudio::job_launcher::impls::Job::Status::isTerminal(job->status) )
         removeSessionTokenForJob(job);

      api::handleUserJobStatusEvent(job->user);
   };

   auto errorHandler = [](const core::Error& error) -> void
   {
      LOG_DEBUG_MESSAGE("Global Status Monitor could not get job state from Launcher: " + error.getMessage());
   };

   job_launcher::launcherClient()->getJobState(jobId, {}, options().serverUser(), whichCompletionHandler, errorHandler);
}
} // anonymous namespace

// Outside anonymous namespace - defined at namespace scope for test access
Result<std::string> initAuditedJobsKeyImpl(
   const IAuditedJobsConfig& config,
   const server_core::IFileReader& fileReader)
{
   if (!config.isEnabled())
   {
      LOG_DEBUG_MESSAGE("Audited jobs not enabled. Skipping private key initialization");
      return std::string();
   }

   std::string auditedJobKeyPath = config.getPrivateKeyPath();
   LOG_DEBUG_MESSAGE("Audited jobs enabled. Initializing private key from path " + auditedJobKeyPath);

   auto result = fileReader.readString(auditedJobKeyPath);
   if (!result)
   {
      Error error = result.error();
      error.addProperty("description", "Could not read audited-jobs-private-key-path file: " + auditedJobKeyPath);
      return core::Unexpected(error);
   }

   return result.value();
}

void initAuditedJobsKey()
{
   ServerAuditedJobsConfig config;
   server_core::FileSystemReader fileReader;

   auto result = initAuditedJobsKeyImpl(config, fileReader);
   if (!result)
      LOG_ERROR(result.error());
   else
      s_auditedJobsKey = result.value();
}

// Added for testability - Extract the job output truncation logic into a separate function
std::string truncateJobOutput(const std::string& output, 
                              int maxLogCount, 
                              int logCount)
{
   int lineCount = std::count(output.begin(), output.end(), '\n');
   if (logCount + lineCount <= maxLogCount) {
      return output; 
   }
   
   int remainingLines = maxLogCount - logCount;
   size_t pos = 0;
   for (int i = 0; i < remainingLines && pos != std::string::npos; i++) {
      pos = output.find('\n', pos);
      if (pos != std::string::npos) {
         pos++;
      }
   }
   
   std::string truncatedContent;
   if (pos != std::string::npos) {
      truncatedContent = output.substr(0, pos);
      truncatedContent += "...\n";
      truncatedContent += "Job output truncated to " + std::to_string(maxLogCount) + " lines.\n";
   } else {
      truncatedContent = output;
   }
   
   return truncatedContent;
}

void monitorLauncher()
{
   if (!job_launcher::launcherSessionsEnabled(false)) {
      LOG_DEBUG_MESSAGE("Launcher sessions are not enabled - not monitoring Launcher");
      return;
   }

   auto startStream = [=](ExponentialBackoffPtr pBackoff)
   {
      auto onError = [=](const Error& error)
      {
         // keep trying to reconnect on error
         if (!pBackoff->next())
            boost::asio::post(server::server()->ioContext(), monitorLauncher);
      };

      auto onConnect = [=]()
      {
         LOG_INFO_MESSAGE("Successfully connected to Launcher status stream");

         // connection successful - synchronize node state with Launcher
         pBackoff->reset();
         syncLoadBalancerState();
      };

      auto onJobStatus = [=](const json::Object& jobStatus)
      {
         if (jobStatus.isEmpty())
         {
            LOG_INFO_MESSAGE("Launcher status stream ended");

            // status stream ended - reconnect
            if (!pBackoff->next())
               boost::asio::post(server::server()->ioContext(), monitorLauncher);

            return false;
         }

         LOG_DEBUG_MESSAGE("Global status monitor - job status change start: " + jobStatus.writeFormatted());
         handleJobStatusMessage(jobStatus);
         LOG_DEBUG_MESSAGE("Global status monitor - job status change end "); 
         

         return true;
      };

      Error error = job_launcher::launcherClient()->getJobsStatus(options().serverUser(),
                                                                  onJobStatus,
                                                                  onError,
                                                                  nullptr,
                                                                  onConnect);
      if (error)
      {
         log::logErrorAsInfo(error);
         if (!pBackoff->next())
            boost::asio::post(server::server()->ioContext(), monitorLauncher);
      }
   };

   // connect (and reconnect) to the status stream essentially indefinitely
   // if we use up the maximum amount of retries (which is possible with a 32 bit counter)
   // then we will simply reinvoke this function to begin again
   ExponentialBackoffPtr pBackoff =
         boost::make_shared<ExponentialBackoff>(server::server()->ioContext(),
                                                boost::posix_time::milliseconds(100),
                                                boost::posix_time::milliseconds(5000),
                                                std::numeric_limits<unsigned int>::max() - 1,
                                                startStream);
   pBackoff->next();
}

void syncLauncherLoadBalancerNodeState(const boost::function<void()>& onSuccess,
                                       const http::ErrorHandler& onError)
{
   if (!config().launcherBalancingEnabled() || !job_launcher::launcherSessionsEnabled(false)) {
      LOG_DEBUG_MESSAGE("Launcher load balancing is not enabled - not syncing node state with Launcher");
      return;
   }

   // Only send the online nodes to the job launcher so it's not using stale nodes, encurring overhead
   // and so there's a clear signal when a node has gone away so it can cull active jobs
   json::Array nodes = nodeListToJson(config().onlineNodes(true), config().cluster().getProtocolAsString());

   auto onComplete = [=]()
   {
      LOG_DEBUG_MESSAGE("Successfully updated load balancer nodes: " + nodes.writeFormatted());

      if (onSuccess)
         onSuccess();
   };

   auto errHandler = [=](const Error& error)
   {
      int statusCode = safe_convert::stringTo(error.getProperty("statusCode"), 0);
      if (statusCode == http::status::Conflict)
      {
         Error err = error;
         err.addOrUpdateProperty("description",
                                 "Could not sync load balancer node state with the Launcher."
                                    " The Launcher is configured with multiple Local Clusters and"
                                    " it is ambiguous which one should be used to provide session load"
                                    " balancing. Set the " kLauncherBalancingCluster " property to specify which should be used.");
         LOG_ERROR(err);
      }
      else
      {
         Error err = error;
         err.addOrUpdateProperty("description",
                                 "Could not sync load balancer node state with the Launcher because"
                                    " it returned an unexpected status code.");
         LOG_ERROR(err);

      }

      if (onError)
         onError(error);
   };

   Error error = job_launcher::launcherClient()->setLoadBalancerNodes(options().serverUser(),
                                                                      config().launcherBalancingCluster(),
                                                                      nodes,
                                                                      onComplete,
                                                                      errHandler);
   
   // Since we're re-syncing with the Launcher, refresh our cluster cache
   job_launcher::initializeClusterCache(options().serverUser());
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
