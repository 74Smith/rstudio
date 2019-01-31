/*
* SlurmApi.cpp
*
* Copyright (C) 2019 by RStudio, Inc.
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

#include <boost/algorithm/string.hpp>
#include <boost/enable_shared_from_this.hpp>
#include <boost/thread/mutex.hpp>
#include <boost/date_time.hpp>

#include <core/SafeConvert.hpp>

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

static const boost::regex kRStudioJobNameExpr("^" kSlurmJobPrefix);

bool containsField(const JobDesc& job, const std::string& field, const std::string& desc)
{
   bool hasField = (job.find(field) != job.end());
   if (!hasField)
      util::debugLog([desc]() { return "Job returned from Slurm does not contain " + desc + "."; });

   return hasField;
}

Error doParseJob(const std::string& jobStr, JobDesc* job)
{
   // The first key is everything from the start of the string to the first "=" and the first value
   // starts immediately after the first "=" (hence the ++).
   long startPos = jobStr.find("=");
   std::string currentKey = jobStr.substr(0, startPos++);

   boost::sregex_iterator it(jobStr.begin(), jobStr.end(), boost::regex(" ([A-Z][a-zA-Z:]+)="));
   boost::sregex_iterator itEnd;
   for (; it != itEnd; ++it)
   {
      (*job)[currentKey] = jobStr.substr(startPos, it->position() - startPos);
      startPos = it->position() + it->length();
      currentKey = it->str(1);
   }

   // Handle the last value - startPos to the end of the string.
   (*job)[currentKey] = jobStr.substr(startPos);

   return Success();
}

Error parseJobSummary(const std::string& jobStr, JobDesc* job)
{
   Error error = doParseJob(jobStr, job);
   if (error)
      return error;

   if (!containsField(*job, JobField::Id, "an ID") ||
       !containsField(*job, JobField::Name, "a name") ||
       !containsField(*job, JobField::User, "a user"))
   {
      return Error(errc::InvalidResponse, ERROR_LOCATION);
   }

   return Success();
}

// This function does not handle an empty string input.
Error parseJob(const std::string& jobStr, JobDesc* job)
{
   Error error = doParseJob(jobStr, job);
   if (error)
      return error;

   // These are really just here in case of API changes. This doesn't error if the value isn't set
   // (i.e. "(null)" or "Unknown"), only if it doesn't appear in the object at all, which would mean
   // an API change.
   // This also allows other parts of the code to safely assume all fields exist on the JobDesc
   // object.
   if (!containsField(*job, JobField::Command, "a command") ||
       !containsField(*job, JobField::EligibleTime, "an eligible time") ||
       !containsField(*job, JobField::EndTime, "an end time") ||
       !containsField(*job, JobField::ErrorFile, "an error file") ||
       !containsField(*job, JobField::ExitCode, "an exit code") ||
       !containsField(*job, JobField::Id, "an ID") ||
       !containsField(*job, JobField::Input, "an input") ||
       !containsField(*job, JobField::LastCheckTime, "a last-evaluated-for-scheduling time") || // open to rewording on this one
       !containsField(*job, JobField::Name, "a name") ||
       !containsField(*job, JobField::NodeList, "a node list") ||
       !containsField(*job, JobField::OutputFile, "an output file") ||
       !containsField(*job, JobField::Partition, "a partition") ||
       !containsField(*job, JobField::Reason, "a job state reason") ||
       !containsField(*job, JobField::Resources, "job resources") ||
       !containsField(*job, JobField::StartTime, "a start time") ||
       !containsField(*job, JobField::State, "a job state") ||
       !containsField(*job, JobField::SubmitTime, "a job submission time") ||
       !containsField(*job, JobField::User, "a user") ||
       !containsField(*job, JobField::WorkingDir, "a working directory"))
   {
      return Error(errc::InvalidResponse, ERROR_LOCATION);
   }

   return Success();
}

// This function does handle an empty string input (you'll get an empty list of jobs).
Error parseJobSummaries(const std::string& jobsStr, JobList* jobs)
{
   Error error = Success();
   std::vector<std::string> lines;
   boost::split(lines, jobsStr, boost::is_any_of("\n\r"));
   for (const std::string& line: lines)
   {
      // Skip blank lines.
      if (line.empty())
         continue;

      JobDesc jobDesc;
      error = parseJobSummary(line, &jobDesc);

      // Skip jobs which are not from the launcher and jobs which we couldn't parse.
      if (error || !boost::regex_search(jobDesc[JobField::Name], kRStudioJobNameExpr))
         continue;

      (*jobs)[jobDesc[JobField::Id]] = jobDesc;
   }

   return error;
}

// This function does handle an empty string input (you'll get an empty list of jobs).
Error parseJobs(const std::string& jobsStr, JobList* jobs)
{
   Error error = Success();
   std::vector<std::string> lines;
   boost::split(lines, jobsStr, boost::is_any_of("\n\r"));
   for (const std::string& line: lines)
   {
      // Skip blank lines.
      if (line.empty())
         continue;

      JobDesc jobDesc;
      error = parseJob(line, &jobDesc);

      // Skip jobs which are not from the launcher and jobs which we couldn't parse.
      if (error || !boost::regex_search(jobDesc[JobField::Name], kRStudioJobNameExpr))
         continue;

      (*jobs)[jobDesc[JobField::Id]] = jobDesc;
   }

   return error;
}

} // anonymous namespace

const std::string JobField::Command       = "Command";
const std::string JobField::EligibleTime  = "EligibleTime";
const std::string JobField::ErrorFile     = "StdErr";
const std::string JobField::EndTime       = "EndTime";
const std::string JobField::ExitCode      = "ExitCode";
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
   const JobDesc::const_iterator stateField = slurmJobDesc.find(JobField::State);
   const JobDesc::const_iterator reasonField = slurmJobDesc.find(JobField::Reason);
   if ((stateField == slurmJobDesc.end()) || (reasonField == slurmJobDesc.end()))
      return Error(errc::InvalidResponse, ERROR_LOCATION);

   auto it = stateMap_.find(stateField->second);
   if (it == stateMap_.end())
      return Error(errc::ParseError, ERROR_LOCATION);

   pJob->status = it->second;

   it = stateMessageMap_.find(stateField->second);
   if (it != stateMessageMap_.end())
      pJob->statusMessage = it->second;

   if (reasonField->second != "None")
   {
      if (!pJob->statusMessage.empty())
         pJob->statusMessage += " - ";
      pJob->statusMessage += "Reason: " + reasonField->second;
   }

   return Success();
}

Error SlurmApi::getJob(
   const std::string& id,
   const std::string& username,
   boost::function<void(const JobDesc& job, Error error)> onResult)
{
   SlurmCommand getJobCmd = SlurmCommand::Control;
   getJobCmd.args.push_back(ControlOptions::Jobs.toString(id));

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

         error = parseJob(trimmedJob, &desc);
         if (error)
            return onResult(desc, error);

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

         // This is more notable when retrieving a specific job than when retrieving all jobs, in
         // which case you're almost bound to get non-rstudio jobs.
         if (!boost::regex_match(desc[JobField::Name], kRStudioJobNameExpr))
         {
            util::debugLog([id]()
            {
               return "Job with id " + id + " is not an RStudio Launcher job.";
            });
            onResult(desc, Error(errc::JobNotFound, ERROR_LOCATION));
         }

         onResult(desc, Success());
      });
}

Error SlurmApi::getJobs(
   const std::string& username,
   boost::function<void(const JobList&, Error)> onResult)
{
   return getJobSummary(
      username,
      [=](const JobList& jobSummaries, Error error)
      {
         JobList emptyList;
         if (error)
            return onResult(emptyList, error);

         if (jobSummaries.empty())
            return onResult(emptyList, Success());

         std::string jobIds;
         auto jobs = boost::make_shared<JobList>();
         auto mutex = boost::make_shared<boost::mutex>();
         auto hadError = boost::make_shared<bool>(false);
         const size_t jobSummariesCount = jobSummaries.size();
         for (auto jobSummary: jobSummaries)
         {
            SlurmCommand jobsCmd = SlurmCommand::Control;
            jobsCmd.args.push_back(ControlOptions::Jobs.toString(jobSummary.first));

            error = doExecCmd(
               jobsCmd,
               username,
               [jobs, mutex, hadError, jobSummariesCount, onResult](const std::string& jobsStr, Error error)
               {
                  boost::lock_guard<boost::mutex> lock(*mutex);
                  if (*hadError)
                     return;

                  if (error)
                  {
                     *hadError = true;
                     return onResult(*jobs, error);
                  }

                  JobDesc jobDesc;
                  error = parseJob(jobsStr, &jobDesc);

                  if (error)
                  {
                     *hadError = true;
                     return onResult(*jobs, error);
                  }

                  (*jobs)[jobDesc[JobField::Id]] = jobDesc;
                  if (jobs->size() == jobSummariesCount)
                     onResult(*jobs, Success());

               });

            if (error)
               return onResult(emptyList, error);
         }
      });
}

Error SlurmApi::getJobsSync(const std::string& username, JobList* pJobs)
{
   SlurmCommand jobsCmd = SlurmCommand::Control;
   jobsCmd.args.push_back(ControlOptions::Jobs.toString());

   ProcessResult result;
   Error error = command_utils::runCommand(jobsCmd.cmd, username, jobsCmd.args, &result);

   if (error)
      return error;

   if (result.exitStatus || !result.stdErr.empty())
   {
      if (!result.stdErr.empty())
         util::debugLog([result]() { return "Failed to retrieve jobs: " + result.stdErr; });
      return Error(errc::toSlurmErrorCode(result.stdErr), ERROR_LOCATION);
   }

   return parseJobs(result.stdOut, pJobs);
}

Error SlurmApi::getPartitions(
   const std::string& username,
   boost::function<void(const std::vector<std::string>&, Error)> onResult)
{
   return doExecCmd(
      SlurmCommand::Partitions,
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

Error SlurmApi::submitJob(
   JobPtr pJob,
   const std::string& username,
   boost::function<void(Error)> onResult)
{
   SlurmCommand submitJobCommand;
   auto fullJobName = boost::make_shared<std::string>();
   jobToSlurmCommand(pJob, username != pJob->user, fullJobName.get(), &submitJobCommand);
   pJob->submissionTime = boost::posix_time::microsec_clock::universal_time();

   return doExecCmd(
      submitJobCommand,
      username,
      [=](const std::string& cmdResult, Error error)
   {
      // If there was an error check if the job was still submitted.
      if (error)
      {
         // Get all jobs for current user with long format.
         Error runErr = getJobSummary(
            "",
            username,
            false,
            [pJob, onResult, error, fullJobName](const JobList& jobList, Error jobSummaryError)
         {
            if (jobSummaryError)
               return onResult(jobSummaryError);

            for (const auto job: jobList)
            {
               if (job.second.find(JobField::Name)->second == *fullJobName)
               {
                  pJob->id = job.first;
                  jobSummaryError = updateJobInfo(job.second, pJob);
                  return onResult(jobSummaryError);
               }
            }

            // The job really didn't get submitted. Return the original error.
            return onResult(error);
         });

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
         std::string message =
            "Unexpected response for job " +
            pJob->name +
            " submitted " +
            (pJob->user.empty() ? "by " + username: "on behalf of " + pJob->user) +
            " from Slurm: \"" +
            cmdResult +
            "\".";
         util::debugLog([message]() { return message; });
         return onResult(Error(errc::InvalidResponse, ERROR_LOCATION));
      }

      getJobSummary(
         pJob->id,
         username,
         false, // use long format
         [pJob, onResult](const JobList& jobs, Error jobError)
      {
         if (jobError)
            return onResult(jobError);

         if (jobs.size() > 1)
         {
            std::string message =
               "Received " +
               safe_convert::numberToString(jobs.size()) +
               " jobs from Slurm when expecting 1.";
            util::debugLog([message] { return message; });
            return onResult(Error(errc::InvalidResponse, ERROR_LOCATION));
         }

         jobError = updateJobInfo(jobs.begin()->second, pJob);

         onResult(jobError);
      });
   });
}

Error SlurmApi::getJobSummary(const std::string& username,
                              boost::function<void(const JobList&, Error)> onResult)
{
   return getJobSummary("", username, onResult);
}

Error SlurmApi::getJobSummary(const std::string& id,
                              const std::string& username,
                              boost::function<void(const JobList&, Error)> onResult)
{
   return getJobSummary(id, username, true, onResult);
}


Error SlurmApi::getJobSummary(const std::string& id,
                              const std::string& username,
                              bool shortFormat,
                              boost::function<void(const JobList&, Error)> onResult)
{
   SlurmCommand queueCmd = SlurmCommand::Queue;
   queueCmd.args.push_back(shortFormat ?
       QueueOptions::ShortFormat.toString() :
       QueueOptions::LongFormat.toString());

   if (!id.empty())
      queueCmd.args.push_back(QueueOptions::JobId.toString(id));
   if (username != "*")
      queueCmd.args.push_back(QueueOptions::User.toString(username));

   return doExecCmd(
      queueCmd,
      username,
      [onResult] (const std::string& jobSummStr, Error error)
      {
         JobList jobSummaries;
         if (error)
            return onResult(jobSummaries, error);

         error = parseJobSummaries(jobSummStr, &jobSummaries);
         onResult(jobSummaries, error);
      });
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
   SlurmCommand queueCmd = SlurmCommand::Queue;
   queueCmd.args.push_back(shortFormat ?
                           QueueOptions::ShortFormat.toString() :
                           QueueOptions::LongFormat.toString());

   if (!id.empty())
      queueCmd.args.push_back(QueueOptions::JobId.toString(id));
   if (username != "*")
      queueCmd.args.push_back(QueueOptions::User.toString(username));

   ProcessResult result;
   Error error = command_utils::runCommand(queueCmd.cmd, username, queueCmd.args, &result);

   if (error)
      return error;

   if (result.exitStatus || !result.stdErr.empty())
   {
      if (!result.stdErr.empty())
         util::debugLog([result]() { return "Failed to retrieve job summaries: " + result.stdErr; });
      return Error(errc::toSlurmErrorCode(result.stdErr), ERROR_LOCATION);
   }

   return parseJobSummaries(result.stdOut, pJobSummaries);
}

Error SlurmApi::doExecCmd(const SlurmCommand& command,
                          const std::string& username,
                          boost::function<void(const std::string&, Error)> onResult)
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

      const bool wasError = exitCode || !errorStr->empty();
      if (wasError)
      {
         std::string message =
            command.formatAsString() +
            " exited with code " +
            safe_convert::numberToString(exitCode);
         if (!errorStr->empty())
         {
            message += " and error message \"" + *errorStr + "\"";
            util::debugLog([message]() { return message; });
         }
      }

      if (cmdResult->empty() && wasError)
      {
         err = Error(errc::toSlurmErrorCode(*errorStr), ERROR_LOCATION);
      }

      onResult(*cmdResult, err);
   };

   return command_utils::runCommandAsync(supervisor_, command, username, callbacks);
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
