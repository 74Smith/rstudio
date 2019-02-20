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

#include <boost/algorithm/string.hpp>
#include <boost/date_time.hpp>
#include <boost/format.hpp>
#include <boost/range/algorithm/replace_if.hpp>
#include <boost/regex.hpp>

#include <core/SafeConvert.hpp>
#include <core/zlib/zlib.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/System.hpp>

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

// Miscellaneous constants
const std::string kSlurmJobPrefix = "rsl-";
const boost::regex kRStudioJobNameExpr("^" + kSlurmJobPrefix + "(.+?)-(cmd|exe)=(.+?)-args=(.*?)-in=(.*?)-tags=(.*?)-us=[a-f\\d]{32}$");

const std::string kDefaultOutputFilePostfix = "-%j.out";
const std::string kDefaultErrorFilePostfix = "-%j.err";
const std::string kStdinEscape = "SrunStdInEscape";
const std::string kStdinEscapeStart = " <<" + kStdinEscape + "\n";
const std::string kStdinEscapeEnd = "\n" + kStdinEscape;

const std::string kArgsStart = "-args=";
const std::string kCmdStart = "-cmd=";
const std::string kExeStart = "-exe=";
const std::string kTagsStart = "-tags=";

const std::string kUnknownTime = "Unknown";

inline boost::posix_time::ptime parseTime(const std::string& str)
{
   return boost::date_time::parse_delimited_time<boost::posix_time::ptime>(str, 'T');
}

bool containsField(const JobDesc& job, const std::string& field, const std::string& desc)
{
   bool hasField = (job.find(field) != job.end());
   if (!hasField)
      util::debugLog([desc]() { return "Job returned from Slurm does not contain " + desc + "."; });

   return hasField;
}

inline std::string& replaceSpecialChars(std::string& value)
{
   return boost::replace_if(value, boost::is_any_of("$`\n"), ' ');
}

std::string& escapeValue(std::string& value)
{
   // Escape '%' as '%%'.
   boost::replace_all(value, "%", "%%");

   // Replace ',' with %c
   boost::replace_all(value, ",", "%c");

   return value;
}

std::string& unescapeValue(std::string& value)
{
   // Any % which is preceded by (1 + n*2) '\\'s should not be processed.
   size_t pos = value.find("%");
   while (pos != std::string::npos)
   {
      size_t currPos = pos;
      if (value[pos + 1] == 'c')
      {
         // Find the number of consecutive %'s.
         while (value[--currPos] == '%');

         // If there's an even number of %'s before this %, then this % isn't escaped. If there's an
         // odd number, this % must be escaped.
         if (((pos - (currPos + 1)) % 2) == 0)
            value.replace(pos, 2, ",");
      }

      pos = value.find("%", pos + 1);
   }

   // Now any %'s should be escaped by %.
   boost::replace_all(value, "%%", "%");
   return value;
}

Error makeJobName(JobPtr pJob, std::string* name)
{
   // Build the name.
   std::string commandStr;
   if (!pJob->command.empty())
      commandStr = kCmdStart + pJob->command;
   else
      commandStr = kExeStart + pJob->exe;

   std::string argsStr;
   for (std::string arg: pJob->args)
   {
      // Args themselves can be comma separated lists of things, so enclose them in brackets
      if (argsStr.empty())
         argsStr = arg;
      else
         argsStr += "," + escapeValue(arg) + "";
   }

   std::string tagsStr;
   for (std::string tag: pJob->tags)
   {
      if (tagsStr.empty())
         tagsStr = tag;
      else
         tagsStr += "," + escapeValue(tag);
   }

   std::string fullName = kSlurmJobPrefix +
      pJob->name +
      commandStr +
      kArgsStart + argsStr +
      "-in=" + pJob->stdin +
      kTagsStart + tagsStr +
      "-us=" + system::generateUuid(false);

   // Compress & base64 encode it.
   std::vector<unsigned char> compressedName;
   Error error = zlib::compressString(fullName, &compressedName);
   if (error)
   {
      LOG_ERROR_MESSAGE("An error occurred while compressing job name \"" + fullName + "\"");
      LOG_ERROR(error);
      return error;
   }

   std::string encodedName;
   error = system::crypto::base64Encode(compressedName, &encodedName);
   if (error)
   {
      LOG_ERROR_MESSAGE("An error occurred while base64 encoding job name \"" + fullName + "\"");
      LOG_ERROR(error);
      return error;
   }

   *name = encodedName;
   return Success();
}

Error parseJobName(const std::string& jobName, JobDesc* job)
{
   // base64 decode and then decompress it.
   std::vector<unsigned char> decodedName;
   Error error = system::crypto::base64Decode(jobName, &decodedName);
   if (error)
   {
      // This is less serious, because the job name may not come from the launcher originally.
      util::debugLog([jobName]() { return "Failed to base 64 decode job name \"" + jobName + "\""; });
      return error;
   }

   std::string rawName;
   error = zlib::decompressString(decodedName, &rawName);
   if (error)
   {
      // This is less serious, because the job name may not come from the launcher originally.
      util::debugLog([jobName]() { return "Failed to decompress job name \"" + jobName + "\""; });
      return error;
   }

   // Now parse the values encoded into the name out. There are 7 parts that should be captured by
   // the regex.
   boost::smatch match;
   if (!boost::regex_match(rawName, match, kRStudioJobNameExpr) || (match.size() != 7))
   {
      util::debugLog([jobName]() { return "Failed to parse job name \"" + jobName + "\""; });
      return Error(errc::ParseError, ERROR_LOCATION);
   }

   // Ignore the first part - it's the entire matched string.
   // The second part is the job name itself.
   (*job)[JobField::Name] = match.str(1);

   // The third part is whether this is a command or an exe.
   // The fourth part is the command/exe itself.
   if (match.str(2) == "cmd")
   {
      (*job)[JobField::Command] = match.str(3);
      (*job)[JobField::Exe] = "";
   }
   else if (match.str(2) == "exe")
   {
      (*job)[JobField::Command] = "";
      (*job)[JobField::Exe] = match.str(3);
   }
   else
   {
      util::debugLog([jobName]()
                     {
                        return "Failed to parse job name \"" +
                               jobName +
                               "\" - no command or exe found";
                     });
      return Error(errc::ParseError, ERROR_LOCATION);
   }

   // The fifth part is the arguments.
   (*job)[JobField::Arguments] = match.str(4);

   // The sixth part is the input.
   (*job)[JobField::Input] = match.str(5);

   // The last part is the tags.
   (*job)[JobField::Tags] = match.str(6);

   return Success();
}

void parseCommaList(const std::string& strList, std::vector<std::string>* list)
{
   std::vector<std::string> split;
   boost::split(split, strList, boost::is_any_of(","));
   for (std::string value: split)
   {
      list->push_back(unescapeValue(value));
   }
}

Error doParseJob(const std::string& jobStr, JobDesc* job)
{
   // The first key is everything from the start of the string to the first "=" and the first value
   // starts immediately after the first "=" (hence the ++).
   long startPos = jobStr.find("=");
   std::string currentKey = jobStr.substr(0, startPos++);

   boost::sregex_iterator it(jobStr.begin(), jobStr.end(), boost::regex(" ([A-Z][a-zA-Z:/_]+)="));
   boost::sregex_iterator itEnd;
   for (; it != itEnd; ++it)
   {
      (*job)[currentKey] = jobStr.substr(startPos, it->position() - startPos);
      startPos = it->position() + it->length();
      currentKey = it->str(1);
   }

   // Handle the last value - startPos to the end of the string.
   (*job)[currentKey] = jobStr.substr(startPos);

   // These three fields are in every job regardless.
   if (!containsField(*job, JobField::Id, "an ID") ||
       !containsField(*job, JobField::Name, "a name") ||
       !containsField(*job, JobField::User, "a user"))
   {
      return Error(errc::InvalidResponse, ERROR_LOCATION);
   }

   Error error = parseJobName((*job)[JobField::Name], job);
   if (error)
      return error;

   // These fields should be on the job now.
   if (!containsField(*job, JobField::Arguments, "arguments") ||
       !containsField(*job, JobField::Command, "a command") ||
       !containsField(*job, JobField::Exe, "an exe") ||
       !containsField(*job, JobField::Tags, "tags"))
   {
      return Error(errc::ParseError, ERROR_LOCATION);
   }

   return Success();
}

} // anonymous namespace

bool isDefaultSlurmOutputFile(const JobPtr& pJob, const std::string& filePath)
{
   // We know whether a file is default based on whether it has the same location & name we would
   // generate if none were specified.
   const boost::regex expr("(?:" + pJob->workingDirectory + "/)?" +
                           replaceSpecialChars(pJob->name) + "-" + pJob->id + ".(?:out|err)");


   return boost::regex_match(filePath, expr);
}

// This function does not handle an empty string input.
Error parseSlurmJob(const std::string& jobStr, JobDesc* job)
{
   Error error = doParseJob(jobStr, job);
   if (error)
      return error;

   // These are really just here in case of API changes. This doesn't error if the value isn't set
   // (i.e. "(null)" or "Unknown"), only if it doesn't appear in the object at all, which would mean
   // an API change.
   // This also allows other parts of the code to safely assume all fields exist on the JobDesc
   // object.
   if (!containsField(*job, JobField::EligibleTime, "an eligible time") ||
       !containsField(*job, JobField::EndTime, "an end time") ||
       !containsField(*job, JobField::ErrorFile, "an error file") ||
       !containsField(*job, JobField::ExitCode, "an exit code") ||
       !containsField(*job, JobField::Input, "an input") ||
       !containsField(*job, JobField::LastCheckTime, "a last-evaluated-for-scheduling time") || // open to rewording on this one
       !containsField(*job, JobField::NodeList, "a node list") ||
       !containsField(*job, JobField::OutputFile, "an output file") ||
       !containsField(*job, JobField::Partition, "a partition") ||
       !containsField(*job, JobField::Reason, "a job state reason") ||
       !containsField(*job, JobField::Resources, "job resources") ||
       !containsField(*job, JobField::StartTime, "a start time") ||
       !containsField(*job, JobField::State, "a job state") ||
       !containsField(*job, JobField::SubmitTime, "a job submission time") ||
       !containsField(*job, JobField::WorkingDir, "a working directory"))
   {
      return Error(errc::InvalidResponse, ERROR_LOCATION);
   }

   return Success();
}

Error parseSlurmJobSummary(const std::string& summaryStr, JobDesc* summary)
{
   return doParseJob(summaryStr, summary);
}

// This function does handle an empty string input (you'll get an empty list of jobs).
Error parseSlurmJobs(const std::string& jobsStr, JobList* jobs)
{
   std::vector<std::string> lines;
   boost::split(lines, jobsStr, boost::is_any_of("\n\r"));
   for (const std::string& line: lines)
   {
      // Skip blank lines.
      if (line.empty())
         continue;

      // Skip jobs which are not from the launcher and jobs which we couldn't parse.
      JobDesc jobDesc;
      if (parseSlurmJob(line, &jobDesc))
         continue;

      (*jobs)[jobDesc[JobField::Id]] = jobDesc;
   }

   return Success();
}

// This function does handle an empty string input (you'll get an empty list of jobs).
Error parseSlurmJobSummaries(const std::string& summariesStr, JobList* summaries)
{
   std::vector<std::string> lines;
   boost::split(lines, summariesStr, boost::is_any_of("\n\r"));
   for (const std::string& line: lines)
   {
      // Skip blank lines.
      if (line.empty())
         continue;

      // Skip jobs which are not from the launcher and jobs which we couldn't parse.
      JobDesc summary;
      if (parseSlurmJobSummary(line, &summary))
         continue;

      (*summaries)[summary[JobField::Id]] = summary;
   }

   return Success();
}

Error updateJobInfo(const JobDesc& slurmJob, JobPtr pJob)
{
   JobState::toJobStatus(slurmJob, pJob);

   // It's possible a job could be complete before the job is updated. In that case end time is also likely to be the
   // same (or microseconds off of) the submission time. If necessary, we could check all time fields here for the
   // lastUpdateTime value.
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

   replaceSpecialChars(pJob->stdoutFile);
   replaceSpecialChars(pJob->stderrFile);

   return Success();
}

Error slurmJobToJob(const JobDesc& slurmJob, JobPtr* ppJob)
{
   JobPtr pJob = boost::make_shared<Job>();
   pJob->id = slurmJob.find(JobField::Id)->second;
   pJob->name = slurmJob.find(JobField::Name)->second;

   // Parse arguments & tags.
   parseCommaList(slurmJob.find(JobField::Arguments)->second, &pJob->args);
   parseCommaList(slurmJob.find(JobField::Tags)->second, &pJob->tags);

   // User is in the form "uname(uid)". Just return the "uname" part.
   std::vector<std::string> splitVec;
   boost::split(splitVec, slurmJob.find(JobField::User)->second, boost::is_any_of("("));
   pJob->user = splitVec[0];

   // Job can only be running on one queue.
   pJob->queues.push_back(slurmJob.find(JobField::Partition)->second);
   pJob->workingDirectory = slurmJob.find(JobField::WorkingDir)->second;

   const std::string& host = slurmJob.find(JobField::NodeList)->second;
   if (host != "(null)")
      pJob->host = host;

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

   // ExitCode is nonsense in these scenarios.
   if ((pJob->status != Job::Status::Pending) &&
      (pJob->status != Job::Status::Running) &&
      (pJob->status != Job::Status::Suspended))
   {
      // ExitCode is in the from "script:slurm". We want whichever is non-zero.
      splitVec.clear();
      boost::split(splitVec, slurmJob.find(JobField::ExitCode)->second, boost::is_any_of(":"));

      // The script error code is nonsense if the slurm error code is non-zero.
      if (splitVec[1] == "0")
         pJob->exitCode = safe_convert::stringTo<int>(splitVec[0]);
   }

   pJob->command = slurmJob.find(JobField::Command)->second;
   pJob->exe = slurmJob.find(JobField::Exe)->second;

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

Error jobToSlurmCommand(JobPtr pJob, bool setUser, std::string* fullName, SlurmCommand* slurmCommand)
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

   // We encode a number of details in the job name.
   Error error = makeJobName(pJob, fullName);
   if (error)
      return error;

   slurmCommand->args.push_back(BatchOptions::JobName.toString(*fullName));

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

   std::string outputFile, errorFile;
   if (!pJob->stdoutFile.empty())
      outputFile = pJob->stdoutFile;
   else
      outputFile = pJob->name + kDefaultOutputFilePostfix;

   if (!pJob->stderrFile.empty())
      errorFile = pJob->stderrFile;
   else
      errorFile = pJob->name + kDefaultErrorFilePostfix;

   slurmCommand->args.push_back(
      BatchOptions::Output.toString("'" + replaceSpecialChars(outputFile) + "'"));
   slurmCommand->args.push_back(
      BatchOptions::Error.toString("'" + replaceSpecialChars(errorFile) + "'"));

   return Success();
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
