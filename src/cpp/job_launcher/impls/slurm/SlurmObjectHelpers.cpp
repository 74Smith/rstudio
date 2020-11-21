/*
* SlurmObjectHelpers.cpp
*
* Copyright (C) 2020 by RStudio, PBC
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

#include <core/Thread.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/ShellUtils.hpp>
#include <core/system/System.hpp>
#include <core/zlib/zlib.hpp>

#include <shared_core/FilePath.hpp>
#include <shared_core/SafeConvert.hpp>
#include <shared_core/system/User.hpp>

#include <launcher/Util.hpp>

#include "Constants.hpp"
#include "CommandUtils.hpp"
#include "Options.hpp"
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
// Deprecated values - kept to parse old job in case they're still around after upgrade.
const std::string kSlurmJobPrefix = "rsl-";
const boost::regex kRStudioJobNameExpr("^" + kSlurmJobPrefix + "(.+?)-(cmd|exe)=(.+?)-args=(.*?)-in=(.*?)-tags=(.*?)-us=[a-f\\d]{32}$");

// New job name prefix.
constexpr char const* kSlurmJobNamePrefix = "[RStudio Launcher] ";

constexpr char const* kDefaultOutputFilePostfix = "-%j.out";
constexpr char const* kDefaultErrorFilePostfix = "-%j.err";
const std::string kStdinEscape = "SrunStdInEscape";
const std::string kStdinEscapeStart = " <<\"" + kStdinEscape + "\"\n";
const std::string kStdinEscapeEnd = "\n" + kStdinEscape;

constexpr char const* kArgsStart = "args=";
constexpr char const* kConStart = "con=";
constexpr char const* kCmdStart = "cmd=";
constexpr char const* kExeStart = "exe=";
constexpr char const* kStdInStart = "stdin=";
constexpr char const* kTagsStart = "tags=";

constexpr char const* kJobResp = "Job";
constexpr char const* kNodeResp = "Node";

constexpr char const* kMagicCommand = "(echo && echo " kStreamEndMagic ") | tee /dev/stderr" ;

constexpr char const* kGpusResource = "GPUs";

// Forward decl of functions:
std::string escapeValue(const std::string& value);

thread::ThreadsafeSet<std::string>& jobsToSkip()
{
   static thread::ThreadsafeSet<std::string> set;
   return set;
}

std::string buildJobMetadata(const JobPtr& job)
{
   std::string cmdArgs;
   for (const std::string& arg : job->args)
   {
      if (!cmdArgs.empty())
         cmdArgs += ",";

      cmdArgs += escapeValue(arg);
   }

   std::string tags;
   for (const std::string& tag: job->tags)
   {
      if (!tags.empty())
         tags += ",";

      tags += escapeValue(tag);
   }

   std::string constraints;
   for (const auto& con: job->placementConstraints)
   {
      if (!constraints.empty())
         constraints += ",";

      constraints += escapeValue(escapeValue(con.name) + "=" + escapeValue(con.value));
   }

   std::string jobMetadata =
      (job->args.empty() ? "" : kArgsStart + cmdArgs + ";") +
      (job->command.empty() ? "" : kCmdStart + escapeValue(job->command) + ";") +
      (job->exe.empty() ? "" : kExeStart + escapeValue(job->exe) + ";") +
      (job->stdin.empty() ? "" : kStdInStart + escapeValue(job->stdin) + ";") +
      (job->tags.empty() ? "" : kTagsStart + tags + ";") +
      (job->placementConstraints.empty() ? "" : kConStart + constraints + ";");

   std::string encodedMetadata;
   std::vector<unsigned char> data;
   std::copy(jobMetadata.begin(), jobMetadata.end(), std::back_inserter(data));
   system::crypto::base64Encode(data, encodedMetadata);

   return encodedMetadata;
}

bool containsField(const std::string& responseType,
                   const JobDesc& job,
                   const std::string& field,
                   const std::string& desc)
{
   bool hasField = (job.find(field) != job.end());
   if (!hasField)
      util::debugLog([responseType, desc]() { return responseType + " returned from Slurm does not contain " + desc + "."; });

   return hasField;
}

inline std::string formatFilePath(const std::string& defaultRootPath, const std::string& value)
{
   const auto toReplace =  boost::is_any_of("$`\n/\r");
   if (FilePath::isRootPath(value))
   {
      FilePath filePath(value);
      FilePath parent = filePath.getParent();
      std::string file = filePath.getFilename();
      boost::replace_if(file, toReplace, ' ');
      return parent.completeChildPath(file).getAbsolutePath();
   }
   else
   {
      std::string valueCpy = value;
      return FilePath(defaultRootPath).completeChildPath(
         boost::replace_if(valueCpy, toReplace, ' ')).getAbsolutePath();
   }
}

std::string escapeValue(const std::string& value)
{
   // Escape '%' as '%%'.
   std::string result = boost::replace_all_copy(value, "%", "%p");

   // Replace ',' with %c
   boost::replace_all(result, ",", "%c");

   // Replace ';' with %s
   boost::replace_all(result, ";", "%s");

   // Replace '=' with %e
   boost::replace_all(result, "=", "%e");

   return result;
}

std::string unescapeValue(const std::string& value)
{
   // Any % which is preceded by (1 + n*2) '\\'s should not be processed.
   std::string valueCopy = value;
   size_t pos = valueCopy.find('%');

   // If this % is the last character in the string, there's no point checking whether it escapse something.
   while ((pos != std::string::npos) && (pos < (valueCopy.size() - 1)))
   {
      if (valueCopy[pos + 1] == 'c')
         valueCopy.replace(pos, 2, ",");
      else if (valueCopy[pos + 1] == 's')
         valueCopy.replace(pos, 2, ";");
      else if (valueCopy[pos + 1] == 'e')
         valueCopy.replace(pos, 2, "=");
      else if ((valueCopy[pos + 1] == 'p') || (valueCopy[pos + 1] == '%'))
         valueCopy.replace(pos, 2, "%");
      // This isn't a special character, just replace it with itself.
      else
         valueCopy.replace(pos, 2, std::string(1, valueCopy[pos + 1])); 

      pos = valueCopy.find('%', pos + 1);
   }

   return valueCopy;
}

Error makeJobName(JobPtr pJob, std::string* pName)
{
   // Build the name.
   *pName = kSlurmJobNamePrefix + pJob->name;
   return Success();
}

Error parseJobName(const std::string& jobName, JobDesc* pJob)
{
   std::string jobId = (*pJob)[JobField::Id];

   // base64 decode and then decompress it.
   std::vector<unsigned char> decodedName;
   Error error = system::crypto::base64Decode(jobName, decodedName);
   if (error)
   {
      // This is less serious, because the job name may not come from the launcher originally.
      util::debugLog([jobId]() { return "Failed to base 64 decode job name for job \"" + jobId + "\""; });
      return error;
   }

   std::string rawName;
   error = zlib::decompressString(decodedName, &rawName);
   if (error)
      return error;

   // Now parse the values encoded into the name out. There are 7 parts that should be captured by
   // the regex.
   boost::smatch match;
   if (!boost::regex_match(rawName, match, kRStudioJobNameExpr) || (match.size() != 7))
   {
      util::debugLog([jobId]() { return "Failed to parse job name for job \"" + jobId + "\""; });
      return Error(errc::ParseError, ERROR_LOCATION);
   }

   // Ignore the first part - it's the entire matched string.
   // The second part is the job name.
   (*pJob)[JobField::Name] = match.str(1);

   // The third part is whether this is a command or an exe.
   // The fourth part is the command/exe itself.
   if (match.str(2) == "cmd")
   {
      (*pJob)[JobField::Command] = match.str(3);
      (*pJob)[JobField::Exe] = "";
   }
   else if (match.str(2) == "exe")
   {
      (*pJob)[JobField::Command] = "";
      (*pJob)[JobField::Exe] = match.str(3);
   }
   else
   {
      util::debugLog([jobId]()
                     {
                        return "Failed to parse job comment for job \"" +
                               jobId +
                               "\" - no command or exe found";
                     });
      return Error(errc::ParseError, ERROR_LOCATION);
   }

   // The fifth part is the arguments.
   (*pJob)[JobField::Arguments] = match.str(4);

   // The sixth part is the input.
   (*pJob)[JobField::Input] = match.str(5);

   // The last part is the tags.
   (*pJob)[JobField::Tags] = match.str(6);

   return Success();
}

Error populateJobMetadata(JobDesc* pJob)
{
   // Clear out any previously parsed resources as they aren't useful and ensure all fields which appear in the job desc.
   (*pJob)[JobField::Arguments] = "";
   (*pJob)[JobField::Command] = "";
   (*pJob)[JobField::Constraints] = "";
   (*pJob)[JobField::Exe] = "";
   (*pJob)[JobField::Input] = "";
   (*pJob)[JobField::Tags] = "";

   // Get the real username.
   boost::smatch match;
   if (!boost::regex_search((*pJob)[JobField::User], match, boost::regex("([^(]*)")) || match.size() < 2)
      return Error(
         errc::ParseError,
         "Failed to parse username for job " + (*pJob)[JobField::Id] + " while reading job metadata. Some job details"
                                                                       " may be missing.",
         ERROR_LOCATION);

   // Get the job metadata from the output file. This needs to be done as the job user since that user owns the output
   // file.
   std::string encodedJobMetadata;
   Error error = SlurmApi::readJobMetadata(
      match[1].str(),
      FilePath((*pJob)[JobField::OutputFile]),
      &encodedJobMetadata);
   if (error)
      return Error(
         errc::OutputFileNotFound,
         "Failed to get job metadata line for job " + (*pJob)[JobField::Id] + ". Some job details may be missing.",
         error,
         ERROR_LOCATION);

   if (encodedJobMetadata.empty())
      return Error(
         errc::ParseError,
         "Failed to get job metadata line for job " + (*pJob)[JobField::Id] + ". Some job details may be missing.",
         ERROR_LOCATION);

   std::vector<unsigned char> decodedMetadata;
   error = system::crypto::base64Decode(encodedJobMetadata, decodedMetadata);
   if (error)
      return Error(
         errc::ParseError,
         "Failed to get job metadata line for job " + (*pJob)[JobField::Id] + ". Some job details may be missing.",
         error,
         ERROR_LOCATION);

   std::string jobMetadata(reinterpret_cast<char *>(&decodedMetadata[0]), decodedMetadata.size());
   std::vector<std::string> metadataFields;
   boost::split(metadataFields, jobMetadata, boost::is_any_of(";"));
   for (const std::string& field: metadataFields)
   {
      std::string fieldName = field.substr(0, field.find('=') + 1);
      std::string fieldValue = unescapeValue(field.substr(field.find('=') + 1));

      if (fieldName == kArgsStart)
         (*pJob)[JobField::Arguments] = fieldValue;
      else if (fieldName == kCmdStart)
         (*pJob)[JobField::Command] = fieldValue;
      else if (fieldName == kExeStart)
         (*pJob)[JobField::Exe] = fieldValue;
      else if (fieldName == kTagsStart)
         (*pJob)[JobField::Tags] = fieldValue;
      else if (fieldName == kStdInStart)
         (*pJob)[JobField::Input] = fieldValue;
      else if (fieldName == kConStart)
         (*pJob)[JobField::Constraints] = fieldValue;
      else if (!fieldName.empty() && fieldValue.empty())
         log::logWarningMessage(
            "Unexpected field in job metadata with name \"" + fieldName + "\" and value \"" + fieldValue + "\".",
            ERROR_LOCATION);
   }

   return Success();
}

void parseCommaList(const std::string& strList, std::vector<std::string>* pList)
{
   std::vector<std::string> split;
   boost::split(split, strList, boost::is_any_of(","));
   for (const std::string& value: split)
   {
      if (!value.empty())
         pList->push_back(unescapeValue(value));
   }
}

void doParseControlResponse(const std::string& responseStr, ControlResp* response)
{
   // The first key is everything from the start of the string to the first "=" and the first value
   // starts immediately after the first "=" (hence the ++).
   long startPos = responseStr.find('=');
   std::string currentKey = responseStr.substr(0, startPos++);

   boost::sregex_iterator it(responseStr.begin(), responseStr.end(), boost::regex(" ([A-Z][a-zA-Z:/_]+)="));
   boost::sregex_iterator itEnd;
   for (; it != itEnd; ++it)
   {
      (*response)[currentKey] = responseStr.substr(startPos, it->position() - startPos);
      startPos = it->position() + it->length();
      currentKey = it->str(1);
   }

   // Handle the last value - startPos to the end of the string.
   (*response)[currentKey] = responseStr.substr(startPos);
}

Error parseSlurmNode(const std::string& nodeStr, NodeDesc* node)
{
   doParseControlResponse(nodeStr, node);

   if (!containsField(kNodeResp, *node, NodeField::Host, "a hostname") ||
       !containsField(kNodeResp, *node, NodeField::Address, "an address"))
      return Error(errc::InvalidResponse, ERROR_LOCATION);

   return Success();
}

Error doParseJob(const std::string& jobStr, JobDesc* pJob)
{
   JobDesc job;
   doParseControlResponse(jobStr, &job);

   // These three fields are in every job regardless.
   if (!containsField(kJobResp, job, JobField::Id, "an ID") ||
       !containsField(kJobResp, job, JobField::Name, "a name") ||
       !containsField(kJobResp, job, JobField::User, "a user"))
   {
      return Error(errc::InvalidResponse, ERROR_LOCATION);
   }

   const std::string& jobId = job[JobField::Id];
   if (jobsToSkip().contains(jobId))
      return Success();

   std::string jobName = job[JobField::Name];
   if (job.find(JobField::Comment) != job.end())
   {
      jobName += job[JobField::Comment];
      job[JobField::Comment] = "";
   }

   // First check if the job name matches our expectation. Strip the prefix if it does.
   if (boost::starts_with(jobName, kSlurmJobNamePrefix))
   {
      (*pJob)[JobField::Name] = jobName.substr(std::strlen(kSlurmJobNamePrefix));

      // Short job summaries do not contain this field.
      if (containsField(kJobResp, job, JobField::OutputFile, "an output file"))
      {
         Error error = populateJobMetadata(&job);
         if (error)
            log::logErrorAsWarning(error);
      }
   }
   else
   {
      Error error = parseJobName(jobName, &job);
      if (error)
      {
         util::debugLog([jobId](){ return "Ignoring job " + jobId + " - it is not an RStudio launcher job."; });
         jobsToSkip().insert(jobId);
         return Success();
      }
   }

   *pJob = job;

   return Success();
}

Error parseLongSummary(const std::string& jobStr, JobDesc* pJob)
{
   // This string has no key names - fields will always been in a specifc order with a set length
   // Order is ID, Name, User, State, Reason, Submission Time, Eligible Time, Last Checked Time, Start Time, EndTime, ExitCode, NodeList, OutputFile.
   // All fields are length 20 except Name and OutputFile, which are length 500, Reason, which is length 50, and
   // Exit Code which is length 10.
   // Total length is (20 * 9) + 500 + 50 + 10 + 500 = 1240
   JobDesc job;
   if (jobStr.size() != 1240)
      return Error(errc::InvalidResponse, ERROR_LOCATION);

   // If any single field takes up the full space, there's a possible truncation. We can't know if
   // the value is simply exactly the field length, so return an error. Outside this function, this
   // can be handled by retrieving the detailed job description instead.

   job[JobField::Id] = boost::trim_copy(jobStr.substr(0, 20));
   if (job[JobField::Id].size() == 20) // This shouldn't be possible since JobIds are 32 bit integers.
      return Error(errc::Truncation, ERROR_LOCATION);

   if (jobsToSkip().contains(job[JobField::Id]))
      return Success();

   // We want the pJob to contain the ID even if a truncation error happens so that the detailed
   // description can be retrieved instead.
   *pJob = job;

   std::string fullName = boost::trim_copy(jobStr.substr(20, 500));
   if (fullName.size() == 500)
      return Error(errc::Truncation, ERROR_LOCATION);

   bool encodedName = !boost::starts_with(fullName, kSlurmJobNamePrefix);
   if (!encodedName)
      job[JobField::Name] = boost::replace_all_copy(fullName, kSlurmJobNamePrefix, "");
   else
   {
      Error error = parseJobName(fullName, &job);
      if (error)
      {
         // Clear the ID from the job so it will be ignored correctly.
         pJob->clear();

         LOG_DEBUG_MESSAGE("Ignoring job " + job[JobField::Id] + " - it is not an RStudio launcher job.");
         jobsToSkip().insert(job[JobField::Id]);
         return Success();
      }
   }

   job[JobField::User] = boost::trim_copy(jobStr.substr(520, 20));
   if (job[JobField::User].size() == 20)
      return Error(errc::Truncation, ERROR_LOCATION);

   job[JobField::State] = boost::trim_copy(jobStr.substr(540, 20));
   if (job[JobField::State].size() == 20) // This shouldn't happen unless slurm changes its protocol.
      return Error(errc::Truncation, ERROR_LOCATION);

   job[JobField::Reason] = boost::trim_copy(jobStr.substr(560, 50));
   if (job[JobField::Reason].size() == 50)
      return Error(errc::Truncation, ERROR_LOCATION);

   job[JobField::SubmitTime] = boost::trim_copy(jobStr.substr(610, 20));
   if (job[JobField::SubmitTime].size() == 20) // Same as state.
      return Error(errc::Truncation, ERROR_LOCATION);

   job[JobField::EligibleTime] = boost::trim_copy(jobStr.substr(630, 20));
   if (job[JobField::EligibleTime].size() == 20) // Same as state.
      return Error(errc::Truncation, ERROR_LOCATION);

   job[JobField::LastCheckTime] = boost::trim_copy(jobStr.substr(650, 20));
   if (job[JobField::LastCheckTime].size() == 20) // Same as state.
      return Error(errc::Truncation, ERROR_LOCATION);

   job[JobField::StartTime] = boost::trim_copy(jobStr.substr(670, 20));
   if (job[JobField::StartTime].size() == 20) // Same as state.
      return Error(errc::Truncation, ERROR_LOCATION);

   job[JobField::EndTime] = boost::trim_copy(jobStr.substr(690, 20));
   if (job[JobField::EndTime].size() == 20) // Same as state.
      return Error(errc::Truncation, ERROR_LOCATION);

   job[JobField::ExitCode] = boost::trim_copy(jobStr.substr(710, 10));
   if (job[JobField::ExitCode].size() == 10)
      return Error(errc::Truncation, ERROR_LOCATION);

   job[JobField::NodeList] = boost::trim_copy(jobStr.substr(720, 20));
   if (job[JobField::NodeList].size() == 20)
      return Error(errc::Truncation, ERROR_LOCATION);

   // squeue doesn't replace the %j with the actual job ID
   job[JobField::OutputFile] = boost::replace_all_copy(
      boost::trim_copy(jobStr.substr(740, 500)),
      "%j",
      job[JobField::Id]);
   if (job[JobField::OutputFile].size() == 500)
      return Error(errc::Truncation, ERROR_LOCATION);

   if (!encodedName)
   {
      Error error = populateJobMetadata(&job);
      if (error)
         log::logErrorAsWarning(error);
   }

   *pJob = job;
   return Success();
}

} // anonymous namespace

std::string gpuResourceName(const std::string& type)
{
   if (type.empty())
      return kGpusResource;

   return std::string(kGpusResource) + " (" + type + ")";
}

Error formatUserStoragePath(
   const std::string& user,
   const std::string& userStoragePath,
   std::string* pFormattedPath)
{
   static const boost::regex userTemplate("{USER}");
   static const boost::regex homeTemplate("{HOME}");

   std::string formattedPath = boost::regex_replace(userStoragePath, userTemplate, user);

   FilePath userHomeDir;
   Error error = command_utils::getUserHomeDir(user, &userHomeDir);
   if (error)
      return error;

   if (boost::starts_with(formattedPath, "~"))
      formattedPath = userHomeDir.getAbsolutePath() + formattedPath.substr(1);
   else
      formattedPath = boost::regex_replace(formattedPath, homeTemplate, userHomeDir.getAbsolutePath());

   *pFormattedPath = formattedPath;

   return Success();
}

bool isDefaultSlurmOutputFile(
   const JobPtr& pJob,
   const std::string& filePath)
{
   // We know whether a file is default based on whether it has the same location & name we would
   // generate if none were specified.
   std::string formattedPath;
   Error error = formatUserStoragePath(pJob->user, options().userStoragePath(), &formattedPath);
   if (error)
   {
      LOG_ERROR(error);
      LOG_ERROR_MESSAGE("Failed to get user storage path.");
      return false;
   }

   const boost::regex expr("(?:" + formattedPath + "/?)?" +
                           formatFilePath("", pJob->name) + "-" + pJob->id + ".(?:out|err)");
   return boost::regex_match(filePath, expr);
}

void parseExitCode(
   const std::string& exitCode,
   boost::optional<int>* pExitCode,
   boost::optional<int>* pSignal)
{
   // ExitCode is in the from "script:signal". We want whichever is non-zero.
   // Depending on the source (squeue vs. sbatch) it may already be whichever is non-zero.
   boost::optional<int> ecInt, signal;
   std::vector<std::string> splitVec;
   boost::split(splitVec, exitCode, boost::is_any_of(":"));

   if (splitVec.size() == 1)
      ecInt = safe_convert::stringTo<int>(splitVec[0]);
   else if (splitVec.size() == 2)
   {
      ecInt = safe_convert::stringTo<int>(splitVec[0]);
      signal = safe_convert::stringTo<int>(splitVec[1]);
      if (ecInt && signal && (ecInt != 0) && (signal != 0))
      {
         // Both values are non-zero, this is unexpected. Return the script exit code.
         util::debugLog([exitCode]() { return "Exit code is non-zero for both script and signal values: " + exitCode; });
      }
   }
   else
   {
      util::debugLog([exitCode]() { return "Exit code had unexpected format: " + exitCode; });
   }

   *pExitCode = ecInt;
   *pSignal = signal;
}

Error parseSlurmNodes(const std::string& nodesStr, NodeList* pNodeList)
{
   std::string trimmedCopy = boost::trim_right_copy_if(nodesStr, boost::is_any_of("\r\n"));
   std::vector<std::string> lines;
   boost::split(lines, nodesStr, boost::is_any_of("\r\n"));

   NodeList nodeList;
   for (const std::string& line: lines)
   {
      // No room for bad responses here - all should be valid.
      NodeDesc nodeDesc;
      if (line.empty())
         continue;

      Error error = parseSlurmNode(line, &nodeDesc);
      if (error)
         return error;

      nodeList[nodeDesc[NodeField::Host]] = nodeDesc;
   }

   *pNodeList = nodeList;
   return Success();
}

Error parseSlurmMetrics(const std::string& metricsStr, SlurmMetric* pSlurmMetric)
{
   SlurmMetric metrics;
   std::vector<std::string> splitVec;
   boost::split(splitVec, metricsStr, boost::is_any_of("|"));
   if (splitVec.size() != 3)
   {
      return Error(errc::InvalidResponse, ERROR_LOCATION);
   }

   metrics.cpuTime = splitVec[0];
   metrics.virtualMemory = splitVec[1];
   metrics.residentMemory = splitVec[2];

   *pSlurmMetric = metrics;
   return Success();
}

// This function does not handle an empty string input.
Error parseSlurmJob(const std::string& jobStr, JobDesc* pJobDesc)
{
   Error error = doParseJob(jobStr, pJobDesc);
   if (error || pJobDesc->empty())
      return error;

   // These are really just here in case of API changes. This doesn't error if the value isn't set
   // (i.e. "(null)" or "Unknown"), only if it doesn't appear in the object at all, which would mean
   // an API change.
   // This also allows other parts of the code to safely assume all fields exist on the JobDesc
   // object.
   if (!containsField(kJobResp, *pJobDesc, JobField::EligibleTime, "an eligible time") ||
       !containsField(kJobResp, *pJobDesc, JobField::EndTime, "an end time") ||
       !containsField(kJobResp, *pJobDesc, JobField::ErrorFile, "an error file") ||
       !containsField(kJobResp, *pJobDesc, JobField::ExitCode, "an exit code") ||
       !containsField(kJobResp, *pJobDesc, JobField::Input, "an input") ||
       !containsField(kJobResp, *pJobDesc, JobField::LastCheckTime, "a last-evaluated-for-scheduling time") || // open to rewording on this one
       !containsField(kJobResp, *pJobDesc, JobField::NodeList, "a node list") ||
       !containsField(kJobResp, *pJobDesc, JobField::OutputFile, "an output file") ||
       !containsField(kJobResp, *pJobDesc, JobField::Partition, "a partition") ||
       !containsField(kJobResp, *pJobDesc, JobField::Reason, "a job state reason") ||
       !containsField(kJobResp, *pJobDesc, JobField::Resources, "job resources") ||
       !containsField(kJobResp, *pJobDesc, JobField::StartTime, "a start time") ||
       !containsField(kJobResp, *pJobDesc, JobField::State, "a job state") ||
       !containsField(kJobResp, *pJobDesc, JobField::SubmitTime, "a job submission time") ||
       !containsField(kJobResp, *pJobDesc, JobField::WorkingDir, "a working directory"))
   {
      return Error(errc::InvalidResponse, ERROR_LOCATION);
   }

   // Strip the UID out of the username. If there's no "(" there's nothing to remove.
   std::vector<std::string> splitVec;
   boost::split(splitVec, (*pJobDesc)[JobField::User], boost::is_any_of("("));
   (*pJobDesc)[JobField::User] = splitVec[0];

   // Replace '(null)' hostname with empty string.
   if ((*pJobDesc)[JobField::NodeList] == "(null)")
      (*pJobDesc)[JobField::NodeList] = "";

   return Success();
}

Error parseSlurmJobSummary(const std::string& summaryStr, bool shortSummary, JobDesc* pSummary)
{
   if (!shortSummary)
      return parseLongSummary(summaryStr, pSummary);
   else
      return doParseJob(summaryStr, pSummary);
}

Error parseSlurmJobSummary(const std::string& summaryStr, JobDesc* pSummary)
{
   return parseSlurmJobSummary(summaryStr, true, pSummary);
}

// This function does handle an empty string input (you'll get an empty list of jobs).
Error parseSlurmJobs(const std::string& jobsStr, JobList* pJobList)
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
      if (parseSlurmJob(line, &jobDesc) || jobDesc.empty())
         continue;

      (*pJobList)[jobDesc[JobField::Id]] = jobDesc;
   }

   return Success();
}

// This function does handle an empty string input (you'll get an empty list of jobs).
Error parseSlurmJobSummaries(const std::string& summariesStr, bool shortFormat, JobList* pSummaries)
{
   std::vector<std::string> lines;
   boost::split(lines, summariesStr, boost::is_any_of("\n\r"));
   for (const std::string& line: lines)
   {
      // Skip blank lines.
      if (line.empty())
         continue;

      // Skip jobs which are not from the launcher and jobs which we couldn't parse.
      // Don't skip jobs that failed due to truncation - we need to get them later.
      JobDesc summary;
      Error error = parseSlurmJobSummary(line, shortFormat, &summary);
      if (error && (error.getCode() != errc::Truncation))
         continue;

      // Skip empty jobs - they were not RStudio Jobs.
      if (!summary.empty())
         (*pSummaries)[summary[JobField::Id]] = summary;
   }

   return Success();
}

Error parseSlurmJobSummaries(const std::string& summariesStr, JobList* pSummaries)
{
   return parseSlurmJobSummaries(summariesStr, true, pSummaries);
}

Error getLastUpdateTime(const JobDesc& slurmJob,
                        const std::string& jobStatus,
                        SlurmTimeZonePtr slurmTz,
                        boost::posix_time::ptime* pLastUpdateTime)
{
   // Find the most recently updated time field
   const std::string& submitTime = slurmJob.find(JobField::SubmitTime)->second;
   const std::string& endTime = slurmJob.find(JobField::EndTime)->second;
   const std::string& startTime = slurmJob.find(JobField::StartTime)->second;
   const std::string& lastCheckTime = slurmJob.find(JobField::LastCheckTime)->second;
   const std::string& eligTime = slurmJob.find(JobField::EligibleTime)->second;

   // Sometimes slurm gives a really far away estimate for the time before settling on "I don't
   // know" so filter that out.
   boost::posix_time::ptime lastUpdateTime = slurmTz->parseTime(submitTime);
   boost::posix_time::ptime now =  boost::posix_time::microsec_clock::universal_time();

   // Ignore end time if the job isn't finished.
   boost::posix_time::ptime temp;
   if (Job::Status::isTerminal(jobStatus))
   {
      temp = slurmTz->parseTime(endTime);
      if ((lastUpdateTime.is_not_a_date_time()) ||
          (!temp.is_not_a_date_time() && (temp > lastUpdateTime) && (temp <= now)))
         lastUpdateTime = temp;
   }

   // Ignore the start time if the job hasn't started.
   if (jobStatus != Job::Status::Pending)
   {
      temp = slurmTz->parseTime(startTime);
      if ((lastUpdateTime.is_not_a_date_time()) ||
          (!temp.is_not_a_date_time() && (temp > lastUpdateTime) && (temp <= now)))
         lastUpdateTime = temp;
   }

   temp = slurmTz->parseTime(lastCheckTime);
   if ((lastUpdateTime.is_not_a_date_time()) ||
       (!temp.is_not_a_date_time() && (temp > lastUpdateTime) && (temp <= now)))
      lastUpdateTime = temp;

   temp = slurmTz->parseTime(eligTime);
   if ((lastUpdateTime.is_not_a_date_time()) ||
       (!temp.is_not_a_date_time() && (temp > lastUpdateTime) && (temp <= now)))
      lastUpdateTime = temp;

   if (lastUpdateTime.is_not_a_date_time())
      return Error(errc::ParseError, ERROR_LOCATION);

   *pLastUpdateTime = lastUpdateTime;
   return Success();
}

Error updateJobInfo(const JobDesc& slurmJob, SlurmTimeZonePtr slurmTz, JobPtr pJob)
{
   JobState::toJobStatus(slurmJob, pJob);

   // It's possible a job could be complete before the job is updated. In that case end time is also likely to be the
   // same (or milliseconds off of) the submission time. If necessary, we could check all time fields here for the
   // lastUpdateTime value.
   auto it = slurmJob.find(JobField::SubmitTime);
   boost::posix_time::ptime submitTime = slurmTz->parseTime(it->second);
   if (submitTime.is_not_a_date_time())
      return Error(errc::InvalidResponse, ERROR_LOCATION);
   pJob->submissionTime = submitTime;

   Error error = getLastUpdateTime(slurmJob, pJob->status, slurmTz, &pJob->lastUpdateTime);
   if (error)
      return error;

   if (pJob->stdoutFile.empty())
      pJob->stdoutFile = slurmJob.find(JobField::OutputFile)->second;
   if (pJob->stderrFile.empty())
      pJob->stderrFile = slurmJob.find(JobField::ErrorFile)->second;
   if (pJob->workingDirectory.empty())
      pJob->workingDirectory = slurmJob.find(JobField::WorkingDir)->second;

   if (Job::Status::isTerminal(pJob->status))
   {
      boost::optional<int> exitCode, signal;
      parseExitCode(slurmJob.find(JobField::ExitCode)->second, &exitCode, &signal);
      pJob->exitCode = (signal && (signal != 0)) ? signal : exitCode;
   }

   if (pJob->host.empty() && !slurmJob.find(JobField::NodeList)->second.empty())
      pJob->host = slurmJob.find(JobField::NodeList)->second;

   return Success();
}

Error updateJobMetadata(const JobDesc& slurmJob, JobPtr pJob)
{
   // Parse arguments, constraints, and tags.
   std::vector<std::string> constraints;

   // These values shouldn't change, but it's possible we don't have access to these values if the job metadata couldn't
   // be retrieved so don't re-populate them if they've already been populated.
   if (pJob->args.empty())
      parseCommaList(slurmJob.find(JobField::Arguments)->second, &pJob->args);
   if (pJob->tags.empty())
      parseCommaList(slurmJob.find(JobField::Tags)->second, &pJob->tags);
   if (pJob->placementConstraints.empty())
      parseCommaList(slurmJob.find(JobField::Constraints)->second, &constraints);

   for (const auto& constraint: constraints)
   {
      std::vector<std::string> split;
      boost::split(split, constraint, boost::is_any_of("="));
      if (split.size() != 2)
         return Error(
            errc::ParseError,
            "Unexpected format for \"constraint\" field in job metadata for job " + pJob->id + ": " + constraint,
            ERROR_LOCATION);

      pJob->placementConstraints.emplace_back(unescapeValue(split[0]), unescapeValue(split[1]));
   }

   const std::string& input = slurmJob.find(JobField::Input)->second;
   if ((input != "/dev/null") && pJob->stdin.empty())
      pJob->stdin = input;

   if (pJob->command.empty() && pJob->exe.empty())
   {
      pJob->command = slurmJob.find(JobField::Command)->second;
      pJob->exe = slurmJob.find(JobField::Exe)->second;
   }

   return Success();
}

Error slurmJobToJob(const JobDesc& slurmJob, SlurmTimeZonePtr slurmTz, JobPtr* ppJob)
{
   JobPtr pJob = boost::make_shared<Job>();
   pJob->id = slurmJob.find(JobField::Id)->second;
   pJob->name = slurmJob.find(JobField::Name)->second;

   Error error = updateJobMetadata(slurmJob, pJob);
   if (error)
      return error;

   pJob->user = slurmJob.find(JobField::User)->second;

   // Job can only be running on one queue.
   pJob->queues.push_back(slurmJob.find(JobField::Partition)->second);
   pJob->workingDirectory = slurmJob.find(JobField::WorkingDir)->second;

   const std::string& host = slurmJob.find(JobField::NodeList)->second;
   if (host != "(null)")
      pJob->host = host;

   // Parse the resource limits.
   std::vector<std::string> resources;
   boost::split(resources, slurmJob.find(JobField::Resources)->second, boost::is_any_of(","));
   for (const auto& resource: resources)
   {
      std::vector<std::string> split;
      boost::split(split, resource, boost::is_any_of("="));
      if (split.size() == 2)
      {
         const std::string& key = split[0];
         const std::string& value = split[1];
         if (key == "cpu")
         {
            pJob->resourceLimits.emplace_back(
                  ResourceLimit::Type::CpuCount,
                  value);
         }
         else if (key == "mem")
         {
            pJob->resourceLimits.emplace_back(
                  ResourceLimit::Type::Memory,
                  value);
         }
      }
   }

   // Parse the extra resource limits
   if (slurmJob.find(JobField::ExtraResources) != slurmJob.end())
   {
      std::vector<std::string> extraResources;
      boost::split(extraResources, slurmJob.find(JobField::ExtraResources)->second, boost::is_any_of(","));
      for (const auto& resource: extraResources)
      {
         std::vector<std::string> split;
         boost::split(split, resource, boost::is_any_of(":"));
         // The format is either gpu:<num> or gpu:<type>:<num>, so there should be 2 or 3 values. Otherwise skip it.
         if ((split.size() > 1) && (split.size() < 4) && (split[0] == "gpu"))
         {
            if (split.size() > 2)
               pJob->resourceLimits.emplace_back(gpuResourceName(split[1]), split[2]);
            else
               pJob->resourceLimits.emplace_back(gpuResourceName(), split[1]);
         }
      }
   }

   // Update the status
   JobState::toJobStatus(slurmJob, pJob);

   if (Job::Status::isTerminal(pJob->status))
   {
      boost::optional<int> exitCode, signal;
      parseExitCode(slurmJob.find(JobField::ExitCode)->second, &exitCode, &signal);
      pJob->exitCode = (signal && (*signal != 0)) ? signal : exitCode;
   }

   pJob->stdoutFile = slurmJob.find(JobField::OutputFile)->second;
   pJob->stderrFile = slurmJob.find(JobField::ErrorFile)->second;

   boost::posix_time::ptime time = slurmTz->parseTime(slurmJob.find(JobField::SubmitTime)->second);
   if (time.is_not_a_date_time())
      return Error(errc::InvalidResponse, ERROR_LOCATION);
   pJob->submissionTime = time;

   error = getLastUpdateTime(slurmJob, pJob->status, slurmTz, &pJob->lastUpdateTime);
   if (error)
      return error;

   *ppJob = pJob;
   return Success();
}

Error jobToSlurmCommand(
   JobPtr pJob,
   bool setUser,
   const std::string& defaultOutputDir,
   std::string* pFullName,
   SlurmCommand* pSlurmJob)
{
   assert(pSlurmJob);
   *pSlurmJob = SlurmCommands::Batch();

   if (!options().allowRequeue())
      pSlurmJob->args().push_back(BatchOptions::NoRequeue().toString());

   // Set up the srun commands for each of the three steps
   SlurmCommand runJobMetadata = SlurmCommands::Run();
   SlurmCommand runJob = SlurmCommands::Run();
   SlurmCommand runJobEnd = SlurmCommands::Run();

   if (!pJob->resourceLimits.empty())
   {
      const std::set<std::string>& gpuTypes = options().gpuTypes();
      for (const ResourceLimit& limit: pJob->resourceLimits)
      {
         // Slurm does not accept fractional values - floor the value.
         // TODO log warning if 0 != fractional part?
         std::string value;
         if (limit.value.find('.') != std::string::npos)
            value = limit.value.substr(0, limit.value.find('.'));
         else
            value = limit.value;

         // All memory resource limit values are indicated in MB. If there are multiple (somehow) the last one will be
         // used.
         if (limit.type == ResourceLimit::Type::CpuCount)
         {
            std::string cpuCount = BatchOptions::CpuCount().toString(value);
            pSlurmJob->args().push_back(cpuCount);
            runJobMetadata.args().push_back(BatchOptions::CpuCount().toString("1"));
            runJob.args().push_back(cpuCount);
            runJobEnd.args().push_back(BatchOptions::CpuCount().toString("1"));
         }
         else if (limit.type == ResourceLimit::Type::Memory)
         {
            std::string memory = BatchOptions::Memory().toString(value).append("M");
            pSlurmJob->args().push_back(memory);
            runJobMetadata.args().push_back(BatchOptions::Memory().toString("1M"));
            runJob.args().push_back(memory);
            runJobEnd.args().push_back(BatchOptions::Memory().toString("1M"));
         }
         else if (limit.type == gpuResourceName())
         {
            double val = safe_convert::stringTo<double>(limit.value, 0.0);
            if (val > 0.0)
            {
               std::string gpu = BatchOptions::GpuCount().toString(value);
               pSlurmJob->args().push_back(gpu);
               runJob.args().push_back(gpu);
            }
         }
         else
         {
            std::string gpuRequest;
            for (const auto& type: gpuTypes)
            {
               if (limit.type == gpuResourceName(type))
               {
                  double val = safe_convert::stringTo<double>(limit.value, 0.0);
                  if (val > 0.0)
                  {
                     if (!gpuRequest.empty())
                        gpuRequest.append(",");
                     gpuRequest.append(type).append(":").append(limit.value);
                  }
               }
            }

            std::string gpu = BatchOptions::GpuCount().toString(gpuRequest);
            pSlurmJob->args().push_back(gpu);
            runJob.args().push_back(gpu);
         }
      }
   }

   const std::set<SlurmConstraint>& custConstraints = options().constraints();
   if (!pJob->placementConstraints.empty())
   {
      for (const auto& con: pJob->placementConstraints)
      {
         auto itr = custConstraints.find(con.name);
         if (con.name == kGresConstraint)
         {
            std::string gres = BatchOptions::Gres().toString(con.value);
            pSlurmJob->args().push_back(gres);
            runJob.args().push_back(gres);
         }
         else if (itr != custConstraints.end())
         {
            std::string arg = "--";
            arg.append(itr->Option).append("=").append(con.value);
            pSlurmJob->args().push_back(arg);
            runJob.args().push_back(arg);
         }
      }
   }

   // Srun arguments have been added, so add the actual command for the job metadata output.
   runJobMetadata.args().emplace_back("echo");
   runJobMetadata.args().emplace_back("-E");
   runJobMetadata.args().push_back(buildJobMetadata(pJob));

   // Arguments are set, so add the actual command.
   runJob.args().push_back(pJob->exe.empty() ? pJob->command : pJob->exe);
   runJob.args().insert(runJob.args().end(), pJob->args.begin(), pJob->args.end());

   // Set up a job step to echo a stream end notification.
   runJobEnd.args().emplace_back("/bin/sh");
   runJobEnd.args().emplace_back("-c");
   runJobEnd.args().emplace_back(kMagicCommand);

   // Set up the sh script as stdIn. Because this is being sent through R sandbox as part of the launch profile, we need
   // to change the escaped \\\n to \\n so it will be sent correctly.
   std::string jobStdin = (pJob->stdin.empty() ? "" : kStdinEscapeStart + pJob->stdin + kStdinEscapeEnd);
   pSlurmJob->stdin() = "#!/bin/sh\n" +
      runJobMetadata.command() + " " + runJobMetadata.escapedArgs() + "\n" +
      runJob.command() + " " + boost::replace_all_copy(runJob.escapedArgs(), "\\\n", "\\n")+ jobStdin + "\n" +
      runJobEnd.command() + " " +boost::replace_all_copy( runJobEnd.escapedArgs(), "\\\n", "\\n");

   // We give the name a prefix, a unique portion and compress it.
   Error error = makeJobName(pJob, pFullName);
   if (error)
      return error;

   // The limit for job name length is 1025.
   if (pFullName->size() <= 1025)
      pSlurmJob->args().push_back(BatchOptions::JobName().toString(*pFullName));
   else if (pFullName->size() <= 2050) // The limit for comment is 1025.
   {
      pSlurmJob->args().push_back(BatchOptions::JobName().toString(pFullName->substr(0, 1024)));
      pSlurmJob->args().push_back(BatchOptions::Comment().toString(pFullName->substr(1024)));
   }
   else
   {
      LOG_ERROR_MESSAGE(
         "Job cannot be submitted. Job name is longer than 2050 characters: "
         + safe_convert::numberToString(pFullName->size()));
      return Error(errc::InvalidRequest, ERROR_LOCATION);
   }

   if (setUser)
   {
      system::User user;
      Error error = system::User::getUserFromIdentifier(pJob->user, user);
      if (error)
      {
         log::logErrorAsWarning(error);
         pSlurmJob->args().push_back(BatchOptions::User().toString(pJob->user));
      }
      else
      {
         pSlurmJob->args().push_back(BatchOptions::User().toString(user.getUsername()));
         pSlurmJob->args().push_back(BatchOptions::Group().toString(std::to_string(user.getGroupId())));
      }
   }

   if (!pJob->queues.empty())
   {
      std::string partitionArg;
      for (const std::string& queue: pJob->queues)
      {
         if (partitionArg.empty())
            partitionArg = queue;
         else
            partitionArg = "," + queue;
      }
      pSlurmJob->args().push_back(BatchOptions::Partitions().toString(partitionArg));
   }

   if (!pJob->workingDirectory.empty())
      pSlurmJob->args().push_back(BatchOptions::WorkingDir().toString(pJob->workingDirectory));


   std::string outputFile, errorFile;
   if (!pJob->stdoutFile.empty())
      outputFile = formatFilePath(defaultOutputDir, pJob->stdoutFile);
   else
      outputFile = formatFilePath(defaultOutputDir, pJob->name + kDefaultOutputFilePostfix);

   if (!pJob->stderrFile.empty())
      errorFile = formatFilePath(defaultOutputDir, pJob->stderrFile);
   else
      errorFile = formatFilePath(defaultOutputDir, pJob->name + kDefaultErrorFilePostfix);

   pSlurmJob->args().push_back(BatchOptions::Output().toString(outputFile));
   pSlurmJob->args().push_back(BatchOptions::Error().toString(errorFile));

   return Success();
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
