/*
* SlurmObjectHelpers.cpp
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

#include "SlurmObjectHelpers.hpp"

#include <cstdlib>

#include <boost/algorithm/string.hpp>
#include <boost/date_time.hpp>
#include <boost/format.hpp>
#include <boost/regex.hpp>

#include <core/SafeConvert.hpp>

#include <launcher/Util.hpp>

#include "Constants.hpp"
#include "SlurmApi.hpp"
#include "SlurmCommand.hpp"
#include "SlurmError.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

namespace {

const std::string kUnknownTime = "Unknown";

inline boost::posix_time::ptime parseTime(const std::string& str)
{
   return boost::date_time::parse_delimited_time<boost::posix_time::ptime>(str, 'T');
}

std::string makeUniqueString()
{
   boost::format formatter("%08X%08X%08X%08X");
   formatter % std::rand() % std::rand() % std::rand() % std::rand();
   return formatter.str();
}

inline std::string doubleQuote(const std::string str)
{
   return "\"\\\"" + str + "\\\"\"";
}

} // anonymous namespace


// Miscallaneous constants
const std::string kStdinEscape = "SrunStdInEscape";
const std::string kStdinEscapeStart = " <<" + kStdinEscape + "\n";
const std::string kStdinEscapeEnd = "\n" + kStdinEscape;
const std::string kTagsStart = "tags=";
const std::string kDefaultOutputFilePostfix = "-%j.out";
const std::string kDefaultErrorFilePostfix = "-%j.err";

Error updateJobInfo(const JobDesc& slurmJob, JobPtr pJob)
{
   JobState::toJobStatus(slurmJob, pJob);

   // It's possible an ad-hoc job could be complete before the job is updated. In that case end time
   // is also likely to be the same (or microseconds off of) the submission time. If necessary,
   // we could check all time fields here for the lastUpdateTime value.
   auto it = slurmJob.find(JobField::SubmitTime);
   if (it->second != kUnknownTime);
      pJob->submissionTime = parseTime(it->second);
   pJob->lastUpdateTime = pJob->submissionTime;

   if (pJob->stdoutFile.empty())
      pJob->stdoutFile = boost::replace_all_copy(
         pJob->name + kDefaultOutputFilePostfix,
         "%j",
         slurmJob.find(JobField::Id)->second);
   if (pJob->stderrFile.empty())
      pJob->stderrFile = boost::replace_all_copy(
         pJob->name + kDefaultErrorFilePostfix,
         "%j",
         slurmJob.find(JobField::Id)->second);

   return Success();
}

Error slurmJobToJob(const JobDesc& slurmJob, JobPtr* ppJob)
{
   JobPtr pJob = boost::make_shared<Job>();
   pJob->id = slurmJob.find(JobField::Id)->second;

   // Parse name & tags from the generated name.
   static const boost::regex nameRegex("^" kSlurmJobPrefix "(.*?)-us=[\\dA-Z]+(?:-tags=(.*))?$");
   boost::smatch match;
   if (boost::regex_match(slurmJob.find(JobField::Name)->second, match, nameRegex) &&
       (match.size() >= 2) && (match.size() <= 3))
   {
      pJob->name = match.str(1);

      if (match.size() == 3)
      {
         std::string tagsStr = match.str(2);
         boost::split(pJob->tags, tagsStr, boost::is_any_of(","));
      }
   }
   else
   {
      util::debugLog([slurmJob]
                     {
                        return "Slurm job did not have a properly formatted name: " +
                               slurmJob.find(JobField::Name)->second;
                     });
      return Error(errc::InvalidResponse, ERROR_LOCATION);
   }

   // User is in the form "uname(uid)". Just return the "uname" part.
   std::vector<std::string> splitVec;
   boost::split(splitVec, slurmJob.find(JobField::User)->second, boost::is_any_of("("));
   pJob->user = splitVec[0];

   // Job can only be running on one queue.
   pJob->queues.push_back(slurmJob.find(JobField::Partition)->second);
   pJob->workingDirectory = slurmJob.find(JobField::WorkingDir)->second;
   pJob->host = slurmJob.find(JobField::NodeList)->second;

   // Parse the resource limits.
   std::vector<std::string> resources;
   boost::split(resources, slurmJob.find(JobField::Resources)->second, boost::is_any_of(","));
   for (std::string resource: resources)
   {
      std::vector<std::string> split;
      boost::split(split, resource, boost::is_any_of("="));
      if (split.size() == 2)
      {
         if (split[0] == "cpu")
         {
            pJob->resourceLimits.push_back(
               ResourceLimit(
                  ResourceLimit::Type::CpuCount,
                  split[1]));
         }
         else if (split[1] == "mem")
         {
            pJob->resourceLimits.push_back(
               ResourceLimit (
                  ResourceLimit::Type::Memory,
                  split[2]));
         }
      }
   }

   // Update the status
   JobState::toJobStatus(slurmJob, pJob);

   // ExitCode is in the from "script:slurm". We want whichever is non-zero.
   splitVec.clear();
   boost::split(splitVec, slurmJob.find(JobField::ExitCode)->second, boost::is_any_of(":"));
   pJob->exitCode = (splitVec[0] == "0") ?
      safe_convert::stringTo<int>(splitVec[1]) :
      safe_convert::stringTo<int>(splitVec[0]);

   pJob->command = slurmJob.find(JobField::Command)->second;

   const std::string& input = slurmJob.find(JobField::Input)->second;
   if (input != "/dev/null")
      pJob->stdin = input;

   pJob->stdoutFile = slurmJob.find(JobField::OutputFile)->second;
   pJob->stderrFile = slurmJob.find(JobField::ErrorFile)->second;

   // TODO: try to get the timezone of the slurm cluster from the `date` command (or something
   // similar).
   pJob->submissionTime = parseTime(slurmJob.find(JobField::SubmitTime)->second);

   // Find the most recently updated time field
   const std::string& endTime = slurmJob.find(JobField::EndTime)->second;
   const std::string& startTime = slurmJob.find(JobField::StartTime)->second;
   const std::string& lastCheckTime = slurmJob.find(JobField::LastCheckTime)->second;
   const std::string& eligTime = slurmJob.find(JobField::EligibleTime)->second;
   static const boost::posix_time::ptime notATime;
   boost::posix_time::ptime lastUpdatedTime;

   if (endTime != kUnknownTime)
      lastUpdatedTime = parseTime(endTime);
   if (startTime != kUnknownTime)
   {
      boost::posix_time::ptime temp = parseTime(startTime);
      if ((notATime == lastUpdatedTime) || (temp > lastUpdatedTime))
         lastUpdatedTime = temp;
   }
   if (lastCheckTime != kUnknownTime)
   {
      boost::posix_time::ptime temp = parseTime(lastCheckTime);
      if ((notATime == lastUpdatedTime) || (temp > lastUpdatedTime))
         lastUpdatedTime = temp;
   }
   if (eligTime != kUnknownTime)
   {
      boost::posix_time::ptime temp = parseTime(eligTime);
      if ((notATime == lastUpdatedTime) || (temp > lastUpdatedTime))
         lastUpdatedTime = temp;
   }
   if (notATime == lastUpdatedTime)
      lastUpdatedTime = pJob->submissionTime;

   pJob->lastUpdateTime = lastUpdatedTime;

   *ppJob = pJob;
   return Success();
}

void jobToSlurmCommand(JobPtr pJob, bool setUser, std::string* fullName, SlurmCommand* slurmCommand)
{
   assert(slurmCommand);
   *slurmCommand = SlurmCommand::Batch;

   // Set up the sh script as stdIn.
   std::string* cmd;
   if (!pJob->exe.empty())
      cmd = &pJob->exe;
   else
      cmd = &pJob->command;
   slurmCommand->stdin = "#!/bin/sh\nsrun " + *cmd;

   for (std::string arg: pJob->args)
      slurmCommand->stdin += " " + arg;

   if (!pJob->stdin.empty())
      slurmCommand->stdin +=  kStdinEscapeStart + pJob->stdin + kStdinEscapeEnd;

   // Set up args.
   std::string tagsStr;
   for (std::string tag: pJob->tags)
   {
      if (tagsStr.empty())
         tagsStr = kTagsStart + tag;
      else
         tagsStr += "," + tag;
   }

   // There should always be a name. One will be set before calling this function if the user didn't
   // specify it.
   *fullName = kSlurmJobPrefix +
               pJob->name +
               "-us=" +
               makeUniqueString() +
               "-" +
               tagsStr;
   slurmCommand->args.push_back(BatchOptions::JobName.toString(doubleQuote(*fullName)));

   // If job name wasn't specified by the user, one should be generated before this is called.

   if (setUser)
      slurmCommand->args.push_back(BatchOptions::User.toString(pJob->user));

   if (!pJob->queues.empty())
   {
      std::string partitionArg;
      for (std::string queue: pJob->queues)
      {
         if (partitionArg.empty())
            partitionArg = queue;
         else
            partitionArg = "," + queue;
      }
      slurmCommand->args.push_back(BatchOptions::Partitions.toString(partitionArg));
   }

   if (!pJob->workingDirectory.empty())
      slurmCommand->args.push_back(BatchOptions::WorkingDir.toString(pJob->workingDirectory));

   if (!pJob->resourceLimits.empty())
   {
      for (ResourceLimit limit: pJob->resourceLimits)
      {
         // Slurm does not accept fractional values - floor the value.
         // TODO log warning if 0 != fractional part?
         std::string value;
         if (limit.value.find('.') != std::string::npos)
            value = limit.value.substr(0, limit.value.find('.'));
         else
            value = limit.value;

         // All memory resource limit values are indicated in MB.
         if (limit.type == ResourceLimit::Type::CpuCount)
            slurmCommand->args.push_back(BatchOptions::CpuCount.toString(value));
         else if (limit.type == ResourceLimit::Type::Memory)
            slurmCommand->args.push_back(BatchOptions::Memory.toString(value));
      }
   }

   if (!pJob->stdoutFile.empty())
      slurmCommand->args.push_back(BatchOptions::Output.toString(doubleQuote(pJob->stdoutFile)));
   else
      slurmCommand->args.push_back(BatchOptions::Output.toString(doubleQuote(pJob->name + kDefaultOutputFilePostfix)));

   if (!pJob->stderrFile.empty())
      slurmCommand->args.push_back(BatchOptions::Error.toString(doubleQuote(pJob->stderrFile)));
   else
      slurmCommand->args.push_back(BatchOptions::Error.toString(doubleQuote(pJob->name + kDefaultErrorFilePostfix)));
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
