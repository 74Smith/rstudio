/*
* SlurmApi.cpp
*
* Copyright (C) 2021 by RStudio, PBC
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

#include "SlurmApi.hpp"

#include <boost/asio.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/enable_shared_from_this.hpp>
#include <boost/thread/mutex.hpp>
#include <boost/date_time.hpp>

#include <shared_core/SafeConvert.hpp>

#include <launcher/Util.hpp>

#include "Constants.hpp"
#include "CommandUtils.hpp"
#include "Options.hpp"
#include "SlurmCommand.hpp"
#include "SlurmError.hpp"
#include "SlurmObjectHelpers.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

namespace {

Error removeOutputFile(const FilePath& file, const std::string& username)
{
   // Empty/non-existent files don't need removing.
   if (file.isEmpty() || !file.exists())
      return Success();

   ProcessResult result;
   Error error = command_utils::runCommand(
      "rm",
      username,
      { "-f", file.getAbsolutePath() },
      &result);

   if (error)
   {
      LOG_ERROR_MESSAGE("Could not delete output file " + file.getAbsolutePath());
      LOG_ERROR(error);
      return error;
   }

   if (result.exitStatus != 0)
   {
      LOG_ERROR_MESSAGE("Deleting output file " + file.getAbsolutePath() +
                        " exited with non-zero code " +
                        safe_convert::numberToString(result.exitStatus));

      util::debugLog([&]() { return "Delete output file stdout: " + result.stdOut + "\n "
                                    "Delete output file stderr: " + result.stdErr; });

      return systemError(result.exitStatus,
                         "Could not delete output file " + file.getAbsolutePath(),
                         ERROR_LOCATION);
   }

   if (file.exists())
   {
      error = systemError(boost::system::errc::permission_denied,
                          "Could not delete output file " + file.getAbsolutePath(),
                          ERROR_LOCATION);

      LOG_ERROR(error);
   }

   return error;
}

}

const std::string NodeField::Host         = "NodeHostName";
const std::string NodeField::Address      = "NodeAddr";

const std::string JobField::Arguments     = "Arguments";
const std::string JobField::Command       = "Command";
const std::string JobField::Comment       = "Comment";
const std::string JobField::Constraints   = "RStudioConstraints";
const std::string JobField::EligibleTime  = "EligibleTime";
const std::string JobField::ErrorFile     = "StdErr";
const std::string JobField::EndTime       = "EndTime";
const std::string JobField::Exe           = "Exe";
const std::string JobField::ExitCode      = "ExitCode";
const std::string JobField::ExtraResources= "TresPerJob";
const std::string JobField::Id            = "JobId";
const std::string JobField::Input         = "StdIn";
const std::string JobField::LastCheckTime = "LastSchedEval";
const std::string JobField::Name          = "JobName";
const std::string JobField::NodeList      = "NodeList";
const std::string JobField::OutputFile    = "StdOut";
const std::string JobField::Partition     = "Partition";
const std::string JobField::Reason        = "Reason";
const std::string JobField::Resources     = "TRES";
const std::string JobField::StartTime     = "StartTime";
const std::string JobField::State         = "JobState";
const std::string JobField::SubmitTime    = "SubmitTime";
const std::string JobField::Tags          = "Tags";
const std::string JobField::User          = "UserId";
const std::string JobField::WorkingDir    = "WorkDir";

// States which should never be achieved:
//   REQUEUED
//   REQUEUE_FED
//   REQUEUE_HOLD
//   RESIZING
//   REVOKED
const std::map<std::string, std::string> JobState::stateMap_ = {
   // Job failed due to launch failure
   { "BF", Job::Status::Failed },
   { "BOOT_FAIL" , Job::Status::Failed },

   // Job explicitly CANCELLED by the user or system admin
   { "CA", Job::Status::Canceled },
   { "CANCELLED", Job::Status::Canceled },

   // Job completed successfully
   { "CD", Job::Status::Finished },
   { "COMPLETED", Job::Status::Finished },

   // Job waiting for allocated resources to be ready for use
   { "CF", Job::Status::Pending },
   { "CONFIGURING", Job::Status::Pending },

   // Job in the process of completing
   { "CG", Job::Status::Running },
   { "COMPLETING", Job::Status::Running },

   // Job terminated due to its deadline
   { "DL", Job::Status::Failed },
   { "DEADLINE", Job::Status::Failed },

   // Job exited with non-zero exit code or other failure condition
   { "F", Job::Status::Failed },
   { "FAILED", Job::Status::Failed },

   // Job terminated due to the failure of one or more allocated nodes
   { "NF", Job::Status::Failed },
   { "NODE_FAIL", Job::Status::Failed },

   // Job experienced an out of memory error
   { "OOM", Job::Status::Failed },
   { "OUT_OF_MEMORY", Job::Status::Failed },

   // Job is waiting for resource allocation
   { "PD", Job::Status::Pending },
   { "PENDING", Job::Status::Pending },

   // Job failed due to being preempted by a higher priority job.
   { "PR", Job::Status::Failed },
   { "PREEMPTED", Job::Status::Failed },

   // Job is currently running
   { "R", Job::Status::Running },
   { "RUNNING", Job::Status::Running },

   // Job is on hold
   { "RD", Job::Status::Pending },
   { "RESV_DEL_HOLD", Job::Status::Pending },

   // Job is being signaled
   // TODO: can a pending job be signaled?
   { "SI" , Job::Status::Running },
   { "SIGNALING", Job::Status::Running },

   // Job has an allocation but execution has been stopped with SIGSTOP signal. CPUs have been retained.
   // TODO: is this resumable?
   { "ST", Job::Status::Suspended },
   { "STOPPED", Job::Status::Suspended },

   // Job has an allocation but execution has been suspended and CPUs have been released for other jobs.
   { "S", Job::Status::Suspended },
   { "SUSPENDED", Job::Status::Suspended },

   // Job terminated upon reaching its time limit
   { "TO", Job::Status::Failed },
   { "TIMEOUT", Job::Status::Failed }
};

const std::map<std::string, std::string> JobState::stateMessageMap_ = {
   // Job failed due to launch failure
   { "BF", "Failed to launch job" },
   { "BOOT_FAIL" , "Failed to launch job" },

   // Job waiting for allocated resources to be ready for use
   { "CF", "Configuring resources" },
   { "CONFIGURING", "Configuring resources" },

   // Job in the process of completing
   { "CG", "Completing" },
   { "COMPLETING", "Completing "},

   // Job terminated due to its deadline
   { "DL", "Terminated due to job deadline" },
   { "DEADLINE", "Terminated due to job deadline" },

   // Job terminated due to the failure of one or more allocated nodes
   { "NF", "Terminated due to node failure" },
   { "NODE_FAIL", "Terminated due to node failure" },

   // Job experienced an out of memory error
   { "OOM", "Terminated due to an out of memory error" },
   { "OUT_OF_MEMORY", "Terminated due to an out of memory error" },

   // Job failed due to being preempted by a higher priority job.
   { "PR", "Job was preempted" },
   { "PREEMPTED", "Job was preempted" },

   // Job is on hold
   { "RD", "Job is on hold" },
   { "RESV_DEL_HOLD", "Job is on hold" },

   // Job is being signaled
   // TODO: can a pending job be signaled?
   { "SI" , "Job is being signaled" },
   { "SIGNALING", "Job is being signaled" },

   // Job has an allocation but execution has been stopped with SIGSTOP signal. CPUs have been retained.
   // TODO: is this resumable?
   { "ST", "Job is stopped and CPUs are retained" },
   { "STOPPED", "Job is stopped and CPUs are retained" },

   // Job has an allocation but execution has been suspended and CPUs have been released for other jobs.
   { "S", "Job is stopped and CPUs have been released" },
   { "SUSPENDED", "Job is stopped and CPUs have been released" },

   // Job terminated upon reaching its time limit
   { "TO", "Terminated due to time limit" },
   { "TIMEOUT", "Terminated due to time limit" }
};

Error JobState::toJobStatus(const JobDesc& slurmJobDesc, JobPtr pJob)
{
   return toJobStatus(slurmJobDesc, &pJob->status, &pJob->statusMessage);
}

Error JobState::toJobStatus(const JobDesc& slurmJobDesc,
                            std::string* pStatus,
                            std::string* pStatusMessage)
{
   std::string status, statusMessage;

   const JobDesc::const_iterator stateField = slurmJobDesc.find(JobField::State);
   const JobDesc::const_iterator reasonField = slurmJobDesc.find(JobField::Reason);
   if ((stateField == slurmJobDesc.end()) || (reasonField == slurmJobDesc.end()))
      return Error(errc::InvalidResponse, ERROR_LOCATION);

   auto it = stateMap_.find(stateField->second);
   if (it == stateMap_.end())
      return Error(errc::ParseError, ERROR_LOCATION);

   status = it->second;

   it = stateMessageMap_.find(stateField->second);
   if (it != stateMessageMap_.end())
      statusMessage = it->second;

   if (reasonField->second != "None")
   {
      if (!statusMessage.empty())
         statusMessage += " - ";
      statusMessage += "Reason: " + reasonField->second;
   }

   if ((status == Job::Status::Canceled) || (status == Job::Status::Failed))
   {
      boost::optional<int> exitCode, signal;
      parseExitCode(slurmJobDesc.find(JobField::ExitCode)->second, &exitCode, &signal);

      // Jobs that were canceled with a non-zero signal were actually killed.
      if ((status == Job::Status::Canceled) && ((*exitCode != 0) || (signal && (*signal != 0))))
         status = Job::Status::Killed;

      // Jobs that failed with a non-zero exit code (i.e. zero signal) are finished, not failed.
      if ((status == Job::Status::Failed) && signal && (*signal == 0))
         status = Job::Status::Finished;
   }

   *pStatus = status;
   *pStatusMessage = statusMessage;

   return Success();
}

void SlurmApi::checkVersion()
{
   static const std::string kSupportedVersion = "slurm 20.02";
   static const boost::regex kSupportedVersionRegex("slurm 20\\.02");
   static const std::string kSupportedVersionMsg = "Supported version: " + kSupportedVersion + ". Using another version of Slurm may result in unexpected behaviour.";

   SlurmCommand verCommand = SlurmCommands::Control();
   verCommand.args().push_back(ControlOptions::Version().toString());

   ProcessResult result;
   Error error = command_utils::runCommand(verCommand.command(), "*", verCommand.args(), &result);

   bool noVersion = false;
   if (error)
   {
      LOG_ERROR(error);
      LOG_WARNING_MESSAGE("Failed to check Slurm version. " + kSupportedVersionMsg);
      noVersion = true;
   }
   if (!result.stdErr.empty())
   {
      LOG_WARNING_MESSAGE("Error while checking Slurm version: " + result.stdErr);
      noVersion = true;
   }
   if (noVersion)
      return;

   std::string trimmedVerStr = boost::trim_copy(result.stdOut);
   if (trimmedVerStr.empty())
   {
      LOG_WARNING_MESSAGE("Failed to check Slurm version. " + kSupportedVersionMsg);
   }
   else if (!boost::regex_search(trimmedVerStr, boost::regex(kSupportedVersionRegex)))
   {
      LOG_WARNING_MESSAGE("The current version of Slurm (" + trimmedVerStr + ") is unsupported. " + kSupportedVersionMsg);
   }
}

void SlurmApi::cancelJob(
   const std::string& id,
   const std::string& username,
   const ControlResponseHandler& onResult)
{
   // Only pending jobs can be canceled.
   doCancelJob(id, username, onResult, "PENDING");
}

void SlurmApi::suspendJob(
   const std::string& id,
   const ControlResponseHandler& onResult)
{
   SlurmCommand suspendCmd = SlurmCommands::Control();
   suspendCmd.args().push_back(ControlOptions::Suspend().toString());
   suspendCmd.args().push_back(id);

   Error error = doExecCmd(
      suspendCmd,
      "*",
      [id, onResult](const std::string& str, Error error)
      {
         if (!str.empty())
         {
            util::debugLog([id, str]()
            { return "Suspend command returned string for job " + id + ": " + str; });
         }

         onResult(error);
      });
}

void SlurmApi::resumeJob(
   const std::string& id,
   const ControlResponseHandler& onResult)
{
   SlurmCommand resumeCmd = SlurmCommands::Control();
   resumeCmd.args().push_back(ControlOptions::Resume().toString());
   resumeCmd.args().push_back(id);

   Error error = doExecCmd(
      resumeCmd,
      "*",
      [id, onResult](const std::string& str, Error error)
      {
         if (!str.empty())
         {
            util::debugLog([id, str]()
                           { return "Resume command returned string for job " + id + ": " + str; });
         }

         onResult(error);
      });

}

void SlurmApi::stopJob(
   const std::string& id,
   const std::string& username,
   const ControlResponseHandler& onResult)
{
   // Only running jobs can be stopped.
   doCancelJob(id, username, onResult, "RUNNING");
}

void SlurmApi::killJob(
   const std::string& id,
   const std::string& username,
   const ControlResponseHandler& onResult)
{
   // You can't filter cancel on multiple states, and we want to cancel jobs that are running and
   // jobs that are suspended. We shouldn't get here if the job hasn't left PENDING and it shouldn't
   // have an effect if the job is already finished.
   doCancelJob(id, username, onResult);
}

Error SlurmApi::getNodes(
   const JobPtr& pJob,
   const GetNodeHandler& onResult)
{
   SlurmCommand showNodeCmd = SlurmCommands::Control();
   showNodeCmd.args().push_back(ControlOptions::Show().toString());
   showNodeCmd.args().push_back(ControlOptions::Node().toString(pJob->host));

   return doExecCmd(
      showNodeCmd,
      "*",
      [=](const std::string& responseStr, Error error)
      {
         std::vector<std::string> emptyVec;
         if (error)
            return onResult(emptyVec, error);

         NodeList nodeList;
         error = parseSlurmNodes(responseStr, &nodeList);
         if (error)
            return onResult(emptyVec, error);
         else if (nodeList.empty())
         {
            LOG_ERROR_MESSAGE("No nodes returned from 'scontrol show nodes' for job " + pJob->id);
            return onResult(emptyVec, Error(errc::InvalidResponse, ERROR_LOCATION));
         }
         else if (nodeList.size() > 1)
         {
            LOG_ERROR_MESSAGE("Multiple nodes returned from 'scontrol show nodes' for job " + pJob->id + " when 1 was expected.");
            return onResult(emptyVec, Error(errc::InvalidResponse, ERROR_LOCATION));
         }

         onResult(
            { nodeList.begin()->second.find(NodeField::Address)->second },
            Success());
      });

}

Error SlurmApi::getMetrics(
   const std::string& id,
   const std::string& username,
   const GetMetricsHandler& onResult)
{
   SlurmCommand statCmd = SlurmCommands::Stat();
   statCmd.args().push_back(StatOptions::Job().toString(id + ".batch"));

   return doExecCmd(
      statCmd,
      username,
      [onResult](const std::string& result, Error error)
      {
         SlurmMetric metrics;
         if (error)
            return onResult(metrics, error);

         error = parseSlurmMetrics(result, &metrics);
         onResult(metrics, error);
      });
}

Error SlurmApi::getJob(
   const std::string& id,
   const std::string& username,
   const GetJobHandler& onResult)
{
   SlurmCommand getJobCmd = SlurmCommands::Control();
   getJobCmd.args().push_back(ControlOptions::Show().toString());
   getJobCmd.args().push_back(ControlOptions::Jobs().toString(id));

   return doExecCmd(
      getJobCmd,
      username,
      [=](const std::string& jobsStr, Error error)
      {
         JobDesc desc;
         if (error)
            return onResult(desc, error);

         std::string trimmedJob = boost::trim_right_copy_if(jobsStr, boost::is_any_of(" \n\t"));
         if (trimmedJob.find("\n") != std::string::npos)
         {
            util::debugLog(
               [id]() { return "Error when retrieving job " + id + ": found multiple jobs."; });
            return onResult(desc, Error(errc::InvalidResponse, ERROR_LOCATION));
         }

         error = parseSlurmJob(trimmedJob, &desc);
         if (error)
            return onResult(desc, error);
         else if (desc.empty())
            return onResult(desc, Error(errc::JobNotFound, "Job " + id + " could not be found.", ERROR_LOCATION));

         if (desc[JobField::Id] != id)
         {
            util::debugLog([id, desc]()
            {
               return "Error when retrieving job " +
                      id +
                      ": recieved job with ID \"" +
                      desc.find(JobField::Id)->second +
                      "\" instead.";
            });
            return onResult(desc, Error(errc::InvalidResponse, ERROR_LOCATION));
         }

         if ((username != "*") && (username != desc[JobField::User]))
            return onResult(desc, Error(errc::JobNotFound, ERROR_LOCATION));

         onResult(desc, Success());
      });
}

Error SlurmApi::getJobsSync(const std::string& username, JobList* pJobs)
{
   SlurmCommand jobsCmd = SlurmCommands::Control();
   jobsCmd.args().push_back(ControlOptions::Show().toString());
   jobsCmd.args().push_back(ControlOptions::Jobs().toString());

   ProcessResult result;
   Error error = command_utils::runCommand(jobsCmd.command(), username, jobsCmd.args(), &result);

   if (error)
      return error;

   if (!result.stdErr.empty())
      util::debugLog(
         [result]() { return "Received message while retrieving jobs: " + result.stdErr; });
   if (result.exitStatus)
      return errc::toSlurmError(result.stdErr, ERROR_LOCATION);

   return parseSlurmJobs(result.stdOut, pJobs);
}

Error SlurmApi::getPartitions(
   const std::string& username,
   const GetPartitionsHandler& onResult)
{
   return doExecCmd(
      SlurmCommands::Partitions(),
      username,
      [=](const std::string& cmdResult, Error error)
   {
      // In this case, it can't be an invalid request since the user doesn't submit anything.
      std::vector<std::string> partitions;
      if (error)
         return onResult(partitions, error);

      boost::split(partitions, cmdResult, boost::is_any_of("\n"));
      onResult(partitions, Success());
   });
}

Error SlurmApi::removeJob(JobPtr pJob)
{
   util::debugLog([&pJob]() { return "Deleting job files for job: " + pJob->id; });

   std::string userStoragePathStr;
   Error error = formatUserStoragePath(pJob->user, options().userStoragePath(), &userStoragePathStr);
   if (error)
      return error;

   FilePath outputFile, errorFile, userStoragePath(userStoragePathStr);
   if (isDefaultSlurmOutputFile(pJob, pJob->stdoutFile))
   {
      if (!FilePath::isRootPath(pJob->stdoutFile))
         outputFile = userStoragePath.completeChildPath(pJob->stdoutFile);
      else
         outputFile = FilePath(pJob->stdoutFile);
   }

   if (isDefaultSlurmOutputFile(pJob, pJob->stderrFile))
   {
      if (!FilePath::isRootPath(pJob->stderrFile))
         errorFile = userStoragePath.completeChildPath(pJob->stderrFile);
      else
         errorFile = FilePath(pJob->stderrFile);
   }

   error = removeOutputFile(outputFile, pJob->user);
   if (error)
      return error;

   return removeOutputFile(errorFile, pJob->user);

}

Error SlurmApi::streamJobs(const std::string& username,
                           const GetJobsHandler& onJobsChunk,
                           StopStreamFlag cancelFlag,
                           boost::shared_ptr<boost::mutex> flagMutex)
{
   SharedThis instance(shared_from_this());

   // Get long format
   Error error = getJobSummary("", username, false, [=](const JobList& jobs, Error error)
   {
      onJobsChunk(jobs, error);

      // Check if we should cancel.
      bool doCancel;
      {
         boost::unique_lock<boost::mutex> lock(*flagMutex);
         doCancel = *cancelFlag;
      }

      if (!doCancel)
      {
         // Wait 5 or seconds before retrying.
         instance->jobStreamTimer_.reset(
            new boost::asio::deadline_timer(ioService_, boost::posix_time::seconds(5)));
         // Check the flag again.
         instance->jobStreamTimer_->async_wait(boost::bind(&SlurmApi::onStreamJobsCallback,
                                                          boost::weak_ptr<SlurmApi>(instance->shared_from_this()),
                                                          boost::asio::placeholders::error,
                                                          username,
                                                          onJobsChunk,
                                                          cancelFlag,
                                                          flagMutex));
      }
   },
   options().verboseDebugLogs());

   // If there was an error updating the job status, try getting the jobs again in 5 seconds.
   if (error)
   {
      LOG_ERROR_MESSAGE("Failed to stream job summaries.");
      LOG_ERROR(error);

      jobStreamTimer_.reset(
         new boost::asio::deadline_timer(ioService_, boost::posix_time::seconds(5)));
      jobStreamTimer_->async_wait(boost::bind(&SlurmApi::onStreamJobsCallback,
                                             boost::weak_ptr<SlurmApi>(shared_from_this()),
                                             boost::asio::placeholders::error,
                                             username,
                                             onJobsChunk,
                                             cancelFlag,
                                             flagMutex));
   }

   return error;
}

Error SlurmApi::submitJob(
   JobPtr pJob,
   const std::string& username,
   const SubmitJobHandler& onResult)
{
   SlurmCommand submitJobCommand;

   std::string userStoragePath;
   Error error = formatUserStoragePath(pJob->user, options().userStoragePath(), &userStoragePath);
   if (error)
      return error;

   // Attempt to create the path, if it doesn't exist.
   FilePath userStorageFilePath(userStoragePath);
   if (!FilePath::isRootPath(userStoragePath))
   {
      if (!pJob->workingDirectory.empty())
         userStorageFilePath = FilePath(pJob->workingDirectory).completeChildPath(userStoragePath);
      else
      {
         error = command_utils::getUserHomeDir(pJob->user, &userStorageFilePath);
         if (error)
            return error;

         userStorageFilePath = userStorageFilePath.completeChildPath(userStoragePath);
      }
   }

   if (!userStorageFilePath.exists())
   {
      std::string absUserStoragePath = userStorageFilePath.getAbsolutePath();
      ProcessResult result;
      error = command_utils::runCommand(
         "mkdir",
         pJob->user,
         { "-p", absUserStoragePath },
         &result);

      if (error)
         return error;

      if (result.exitStatus != 0)
      {
         LOG_ERROR_MESSAGE("Failed to create the output directory " +
                           absUserStoragePath +
                           " with exit status: " +
                           safe_convert::numberToString(result.exitStatus));
         if (!result.stdErr.empty())
            LOG_ERROR_MESSAGE("mkdir error output: " + result.stdErr);

         return systemError(result.exitStatus, ERROR_LOCATION);
      }

      if (!result.stdErr.empty())
         util::debugLog([result, absUserStoragePath]()
            { return "mkdir error output for directory " + absUserStoragePath + ": " + result.stdErr; });
   }

   auto fullJobName = boost::make_shared<std::string>();
   error = jobToSlurmCommand(
      pJob,
      username != pJob->user,
      userStoragePath,
      fullJobName.get(),
      &submitJobCommand);

   if (error)
      return error;

   pJob->submissionTime = boost::posix_time::microsec_clock::universal_time();

   SharedThis instance = shared_from_this();
   GetJobHandler onGetJob = [pJob, onResult, instance](const JobDesc& job, Error jobError)
   {
      if (jobError)
         return onResult(jobError);

      if (job.empty())
      {
         return onResult(
            Error(
               errc::JobNotFound,
               "Submitted job could not be retrieved from Slurm: " + pJob->name,
               ERROR_LOCATION));
      }

      jobError = updateJobInfo(job, instance->slurmTz_, pJob);

      onResult(jobError);
   };

   // If this is an admin user, the job needs to be submitted as root _not_ as the slurm-service-user.
   // The job will be submitted on behalf of the user specified in the request, and Slurm only allows the root user to 
   // do that.
   return doExecCmd(
      submitJobCommand,
      username == "*" ? "root" : username,
      pJob->environment,
      [=](const std::string& cmdResult, Error error)
   {
      GetJobsHandler onGetJobSummaries = [=](const JobList& jobList, Error jobSummaryError)
      {
         if (jobSummaryError)
            return onResult(jobSummaryError);

         // Reverse iterterate to get the most recent job with this name.
         for (auto itr = jobList.rbegin(); itr != jobList.rend(); ++itr)
         {
            if (itr->second.find(JobField::Name)->second == *fullJobName)
            {
               pJob->id = itr->first;
               instance->getJob(
                  pJob->id,
                  username,
                  onGetJob);
               return;
            }
         }

         // The job really didn't get submitted. Return the original error.
         return onResult(error);
      };

      // If there was an error check if the job was still submitted.
      if (error)
      {
         // Get all jobs for current user with long format.
         Error runErr = instance->getJobSummary(
            "",
            username,
            false,
            onGetJobSummaries);

         if (runErr)
            onResult(runErr);

         return;
      }

      // Job submitted successfully.
      static const boost::regex expr("^(\\d+)\n?$");
      boost::smatch match;
      if (boost::regex_search(cmdResult, match, expr) && (match.size() == 2))
         pJob->id = match.str(1);
      else
      {
         LOG_ERROR_MESSAGE("Unexpected response for job " +
                   pJob->name +
                   " submitted " +
                   (pJob->user.empty() ? "by " + username: "on behalf of " + pJob->user) +
                   " from Slurm: \"" +
                   cmdResult +
                   "\".");
         return onResult(Error(errc::InvalidResponse, ERROR_LOCATION));
      }

      instance->getJob(
         pJob->id,
         username,
         onGetJob);
   });
}

Error SlurmApi::readJobMetadata(const std::string& username,
                                const FilePath& outputFile,
                                std::string* pEncodedJobMetadata)
{
   std::string command = "head";
   std::vector<std::string> args = { "-n1", outputFile.getAbsolutePath() };

   ProcessResult result;

   command_utils::runCommand(command, username, args, &result, options().verboseDebugLogs());

   if (result.exitStatus != 0)
   {
      std::string errorMessage = "Failed to open output file \"" +
         outputFile.getAbsolutePath() +
         "\" for user " +
         username;
      if (!result.stdErr.empty())
         errorMessage += " with message: " + result.stdErr;

      return systemError(result.exitStatus, errorMessage, ERROR_LOCATION);
   }
   else
      *pEncodedJobMetadata = result.stdOut;

   return Success();
}


void SlurmApi::doCancelJob(
   const std::string& id,
   const std::string& username,
   const ControlResponseHandler& onResult,
   const std::string& stateFilter)
{
   SlurmCommand cancelCommand = SlurmCommands::Cancel();
   cancelCommand.args().push_back(id);
   if (!stateFilter.empty())
   {
      cancelCommand.args().push_back(CancelOptions::State().toString(stateFilter));
   }

   Error error = doExecCmd(
      cancelCommand,
      username,
      [id, onResult](const std::string& str, Error error)
      {
         if (!str.empty())
         {
            util::debugLog([id, str]()
                           { return "Cancel command returned string for job " + id + ": " + str; });
         }

         onResult(error);
      });

   if (error)
      onResult(error);
}

Error SlurmApi::getJobSummary(const std::string& username,
                              const GetJobsHandler& onResult)
{
   return getJobSummary("", username, onResult);
}

Error SlurmApi::getJobSummary(const std::string& id,
                              const std::string& username,
                              const GetJobsHandler& onResult)
{
   return getJobSummary(id, username, true, onResult);
}


Error SlurmApi::getJobSummary(const std::string& id,
                              const std::string& username,
                              bool shortFormat,
                              const GetJobsHandler& onResult,
                              bool logSpawn)
{
   SlurmCommand queueCmd = SlurmCommands::Queue();
   queueCmd.args().push_back(shortFormat ?
       QueueOptions::ShortFormat().toString() :
       QueueOptions::LongFormat().toString());

   if (!id.empty())
      queueCmd.args().push_back(QueueOptions::JobId().toString(id));
   if (username != "*")
      queueCmd.args().push_back(QueueOptions::User().toString(username));

   return doExecCmd(
      queueCmd,
      username,
      {},
      [shortFormat, onResult] (const std::string& jobSummStr, Error error)
      {
         JobList jobSummaries;
         if (error)
            return onResult(jobSummaries, error);

         error = parseSlurmJobSummaries(jobSummStr, shortFormat, &jobSummaries);
         onResult(jobSummaries, error);
      },
      logSpawn);
}

Error SlurmApi::getJobSummarySync(const std::string& username, JobList* pJobSummaries)
{
   return getJobSummarySync("", username, true, pJobSummaries);
}

Error SlurmApi::getJobSummarySync(const std::string& id,
                                  const std::string& username,
                                  JobList* pJobSummaries)
{
   return getJobSummarySync(id, username, true, pJobSummaries);
}

Error SlurmApi::getJobSummarySync(const std::string& id,
                                  const std::string& username,
                                  bool shortFormat,
                                  JobList* pJobSummaries)
{
   SlurmCommand queueCmd = SlurmCommands::Queue();
   queueCmd.args().push_back(shortFormat ?
                           QueueOptions::ShortFormat().toString() :
                           QueueOptions::LongFormat().toString());

   if (!id.empty())
      queueCmd.args().push_back(QueueOptions::JobId().toString(id));
   if (username != "*")
      queueCmd.args().push_back(QueueOptions::User().toString(username));

   ProcessResult result;
   Error error = command_utils::runCommand(queueCmd.command(), username, queueCmd.args(), &result);

   if (error)
      return error;

   if (!result.stdErr.empty())
      util::debugLog([result]() { return "Received message while retrieving job summaries: " + result.stdErr; });
   if (result.exitStatus)
      return errc::toSlurmError(result.stdErr, ERROR_LOCATION);

   return parseSlurmJobSummaries(result.stdOut, !shortFormat, pJobSummaries);
}

Error SlurmApi::doExecCmd(const SlurmCommand& command,
                          const std::string& username,
                          const CommandResultHandler& onResult)
{
   return doExecCmd(command, username, std::vector<std::pair<std::string, std::string> >(), onResult);
}

Error SlurmApi::doExecCmd(const SlurmCommand& command,
                          const std::string& username,
                          const std::vector<std::pair<std::string, std::string> >& environment,
                          const CommandResultHandler& onResult,
                          bool logSpawn)
{
   boost::shared_ptr<std::string> cmdResult = boost::make_shared<std::string>();
   boost::shared_ptr<std::string> errorStr = boost::make_shared<std::string>();

   ProcessCallbacks callbacks;
   callbacks.onStdout = [cmdResult](ProcessOperations&, const std::string& output)
   {
      *cmdResult += output;
   };

   callbacks.onStderr = [errorStr](ProcessOperations&, const std::string& output)
   {
      *errorStr += output;
   };

   callbacks.onExit = [=](int exitCode)
   {
      Error err = Success();

      if (!errorStr->empty())
      {
         std::string message =
            command.formatAsString() +
            " exited with code " +
            safe_convert::numberToString(exitCode) +
            " and error message \"" +
            *errorStr + "\"";
            util::debugLog([message]() { return message; });
      }

      if (cmdResult->empty() && exitCode)
         err = errc::toSlurmError(*errorStr, ERROR_LOCATION);

      onResult(*cmdResult, err);
   };

   return command_utils::runCommandAsync(supervisor_, command, username, environment, callbacks, nullptr, logSpawn);
}
void SlurmApi::onStreamJobsCallback(const boost::weak_ptr<SlurmApi>& instance,
                          const boost::system::error_code& ec,
                          const std::string& username,
                          const GetJobsHandler& onChunk,
                          const boost::weak_ptr<bool>& cancelFlag,
                          const boost::weak_ptr<boost::mutex> flagMutex)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   StopStreamFlag cFlag = cancelFlag.lock();
   boost::shared_ptr<boost::mutex> fMutex = flagMutex.lock();
   if (cFlag && fMutex)
   {
      boost::unique_lock<boost::mutex> lock(*fMutex);
      if (*cFlag)
         return;
   }
   else
      return;

   if (SharedThis impl = instance.lock())
      impl->streamJobs(username, onChunk, cFlag, fMutex);
}
} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
