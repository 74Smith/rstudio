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

#include <core/ExponentialBackoff.hpp>
#include <core/Log.hpp>
#include <core/system/Crypto.hpp>
#include <server_core/SecureKeyFile.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/SafeConvert.hpp>

#include <server/ServerObject.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <../audited_jobs/AuditDetailsStore.hpp>
#include <../audited_jobs/ServerAuditedJobs.hpp>

#include "Config.hpp"
#include "LoadBalancer.hpp"
#include "../ServerJobLauncher.hpp"

using namespace rstudio::core;
using namespace rstudio::server;
using namespace rstudio::server::audited_jobs;

namespace rstudio {
namespace server {
namespace load_balancer {

using ExecutorWorkGuard = boost::asio::executor_work_guard<boost::asio::io_context::executor_type>;


namespace {

const int kTimeoutSeconds = 30;

boost::shared_ptr<ExecutorWorkGuard> createJobLauncherWork(boost::asio::io_context& pContext)
{
   return boost::make_shared<ExecutorWorkGuard>(pContext.get_executor());
}

void doJobLauncherOperations(boost::asio::io_context& pContext, boost::shared_ptr<ExecutorWorkGuard>& pWork)
{
   // reset pointer to execution work guard
   //
   // it should still be captured by any asynchronous callbacks, but freeing it here
   // prevents the main thread from keeping a strong reference to it and thus blocking forever
   pWork.reset();

   // run io_context until the work item is destroyed (callbacks are completed)
   pContext.run();

   // io_context must be reset before being run again
   pContext.restart();
}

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

core::Error handleJobStatusMessage(const json::Object& jobStatusMessage)
{
   if (jobStatusMessage.isEmpty()) {
      // don't pass me an empty object
      return systemError(boost::system::errc::bad_message,
         "Job status message is empty",
         ERROR_LOCATION);
   }

   std::string jobStatus;
   std::string jobId;

   Error error = json::getOptionalParam(jobStatusMessage, "status", std::string(), &jobStatus);
   error = json::getOptionalParam(jobStatusMessage, "id", std::string(), &jobId);

   if (error)
   {
      return error;
   }

   if (jobStatus == "Finished") {

      job_launcher::launcherClient()->getJobState(jobId, {}, options().serverUser(), [jobId](const rstudio_boost::shared_ptr<rstudio::job_launcher::impls::Job>& job) {
         // check tags to see if the job is an audited job - if not, skip
         std::string tagName = std::string(kAuditedJobTag) + ":true";
         if (!job->hasTag(tagName)) {
            LOG_DEBUG_MESSAGE("Job " + jobId + " is not an audited job, skipping message.");
            return false;
         }
   
         // check if the audited_job record has already been completed
         core::Result<boost::optional<AuditedJob>> auditedJobResult = auditedJobStore().getJobByLauncherJobId(jobId);
         if (!auditedJobResult) {
            Error error = auditedJobResult.error();
            error.addProperty("description", "Error retrieving job " + jobId);
            LOG_ERROR(error);
            return false;
         }
   
         boost::optional<AuditedJob> maybeAuditedJob = auditedJobResult.value();
         if (!maybeAuditedJob) {
            LOG_ERROR_MESSAGE("Audited job " + jobId + " not found in audited jobs table.");
            return false;
         }

         AuditedJob auditedJob = maybeAuditedJob.value();
         if (auditedJob.status == audited_jobs::AuditedJobStatus::COMPLETED) {
            LOG_DEBUG_MESSAGE("Job " + jobId + " has already been completed skipping message.");
            return false;
         }


         std::string storagePath = rstudio::server::audited_jobs::getDefaultJobAuditDetailsPath(auditedJob.id);
         std::string finalJobState = job->toJson().write();      
         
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
            if (error.getProperty("already_locked") == "true") {
               LOG_DEBUG_MESSAGE("Job " + jobId + " already locked by another instance.");
               return false;
            } else {
               error.addProperty("description", "Could not update job " + jobId + " to processed state");
               LOG_ERROR(error);
               return false;
            }
         }

         // setup a workitem to fetch the job output
         boost::asio::io_context pContext;
         auto workItem = createJobLauncherWork(pContext);
         Error fetchOutputError;
         std::string jobOutput = "";
         int logCount = 0;
         int maxLogCount = getServerIntOption(kAuditedJobsLogLimit, 300);

         // Set up the timer to cancel the io_context if it expires
         boost::asio::deadline_timer timer(pContext, boost::posix_time::seconds(kTimeoutSeconds));
         timer.async_wait([&pContext](const boost::system::error_code& ec)
         {
            if (!ec)
            {
               LOG_WARNING_MESSAGE("io_context operation timed out after " + std::to_string(kTimeoutSeconds) + " seconds");
               pContext.stop();
            }
         });

         job_launcher::launcherClient()->getJobOutput(jobId, options().serverUser(), [workItem, &timer, &logCount, &jobOutput, &maxLogCount, &jobId](const json::Object& outputObj) {

            LOG_DEBUG_MESSAGE("Received job output for " + outputObj.write());

            if (outputObj.isEmpty()) {
               timer.cancel();
               return false;
            }

            // Parse the output and outputType from the JSON object
            std::string output;
            std::string outputType;
            Error parseError = json::readObject(outputObj, 
                                           "output", output,
                                           "outputType", outputType);
            
            if (parseError) {
               parseError.addProperty("description", "Could not parse job output for job " + jobId + " - " + parseError.getMessage());
               parseError.addProperty("output", outputObj.write());
               LOG_ERROR(parseError);
               timer.cancel();
               return false;
            }
            
            // Count lines in the actual output content - each newline represents one line
            int lineCount = std::count(output.begin(), output.end(), '\n');
            if (logCount + lineCount > maxLogCount) {
               LOG_WARNING_MESSAGE("Job output for " + jobId + " exceeds log limit of " + std::to_string(maxLogCount) + " lines. Truncating.");
               auto truncatedOutput = truncateJobOutput(output, maxLogCount, logCount);
               json::Object truncatedOutputObj;
               truncatedOutputObj["outputType"] = outputType;
               truncatedOutputObj["output"] = truncatedOutput;
               jobOutput += truncatedOutputObj.write() + "\n";
               timer.cancel();
               return false;
            } else {
               logCount += lineCount;
               jobOutput += outputObj.write() + "\n";
               return true;
            }
         },
         [workItem, &fetchOutputError](const Error& error) {
            fetchOutputError = error;
            LOG_ERROR(error);
         });

         // block until all getJobOutput finish execution - or we timeout.
         doJobLauncherOperations(pContext, workItem);

         std::string jobOutputSignature = "";
         if (fetchOutputError) {
            fetchOutputError.addProperty("description", "Could not fetch job output for job " + jobId);
            LOG_ERROR(fetchOutputError);
         } else {
            std::string auditedJobKeyPath = getServerStringOption(kAuditedJobsPrivateKeyPath);
            if (!auditedJobKeyPath.empty()) {
               std::string key;
   
               Error error = key_file::readSecureKeyFile(auditedJobKeyPath, &key);
               if (error) {
                  error.addProperty("description", "Could not read key file for job " + jobId + " at " + auditedJobKeyPath);
                  LOG_ERROR(error);
               } else {
                  error = rstudio::core::system::crypto::rsaSign(jobOutput, key, &jobOutputSignature);
                  if (error) {
                     error.addProperty("description", "Could not sign job output for job " + jobId);
                     LOG_ERROR(error);
                  }
               }
            }
         }
         
         AuditDetails auditDetails {jobOutput, jobOutputSignature, "", ""};
         Error error = storeAuditDetails(storagePath, auditDetails);
         if (error) {
            error.addProperty("description", "Could not store audit details for job " + jobId);
            LOG_ERROR(error);
         }

         auditedJobUpdateResult = auditedJobStore().completeJob(auditedJob.id);
         if (!auditedJobUpdateResult)
         {
            error.addProperty("description", "Could not mark job " + jobId + " as completed");
            LOG_ERROR(error);
            return false;
         }
         
         return true;

      }, [](const core::Error& error) {
         LOG_WARNING_MESSAGE("Could not get job state from Launcher: " + error.getMessage());
      });
   } else {
      LOG_DEBUG_MESSAGE("Job message status is " + jobStatus + " skipping.");
   }
   return Success();
}

} // anonymous namespace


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

         LOG_DEBUG_MESSAGE("Global status monitor - job status change: " + jobStatus.writeFormatted());
         handleJobStatusMessage(jobStatus);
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
