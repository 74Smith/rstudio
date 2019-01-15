/*
 * Api.cpp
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

#include "Api.hpp"

#include <boost/algorithm/string.hpp>

#include <core/SafeConvert.hpp>

#include <impls/ProcessSpawning.hpp>

#include <launcher/Util.hpp>

#include "CommandUtils.hpp"
#include "Constants.hpp"
#include "Options.hpp"
#include "SlurmJob.hpp"
#include "SlurmObjectHelpers.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

Api::Api(AsioProcessSupervisor& supervisor,
         boost::shared_ptr<UserProfiles> pProfiles,
         const boost::shared_ptr<IFrameworkCommunicator> comms) :
    ApiBase(comms),
    supervisor_(supervisor),
    userProfiles_(pProfiles),
    comms_(comms)
{
    ; // Do nothing.
}

Error Api::init() {
    Error error = ApiBase::init();
    if (error)
       return error;

    error = bootstrap();
    if (error)
       return error;

    return Success();
}

JobStatusNotifierPtr Api::createJobStatusNotifier()
{
    return boost::make_shared<JobStatusNotifier>();
}

JobRepositoryPtr Api::createJobRepository()
{
    return JobRepositoryPtr(new JobRepository());
}

void Api::getClusterInfo(uint64_t requestId, const std::string& username)
{
   // Create a queue array to be populated by the callback from the slurm command and populate the
   // resourceLimits array.
   boost::shared_ptr<json::Array> queues = boost::make_shared<json::Array>();

   ProcessCallbacks callbacks;
   callbacks.onStdout = [queues](ProcessOperations&, const std::string& output)
   {
      std::vector<std::string> lines;
      boost::split(lines, output, boost::is_any_of("\n"));
      for (std::string& line: lines)
      {
         if (!line.empty())
            queues->push_back(json::Value(line));
      }
   };

   SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());
   callbacks.onExit = [instance, requestId, queues, username](int exitCode)
   {
      util::debugLog([=]() {
         return kSlurmPartitionsCmd " exited with code " +
            safe_convert::numberToString(exitCode) +
            " when attempting to retrieve slurm partitions.";
      });

      if (exitCode)
      {
         instance->comms_->sendResponse(
            ErrorResponse(
               requestId,
               instance->nextResponseId(),
               ResponseError::UnknownError,
               "Could not retrieve slurm partitions. Exit code: " +
                  safe_convert::numberToString(exitCode) +
                  "."));
         return;
      }

      // Populate the resource limits.
      std::vector<group::Group> groups;
      if (!instance->getUserGroups(requestId, username, &groups))
         return;

      boost::shared_ptr<json::Array> resourceLimits = boost::make_shared<json::Array>();

      std::string cpuLimitStr, cpuDefaultStr;
      double cpuLimit = instance->userProfiles_->cpuLimit(groups, username);
      double defaultCpu = instance->userProfiles_->defaultCpu(groups, username);
      if (cpuLimit != 0.0)
         cpuLimitStr = safe_convert::numberToString(cpuLimit);
      if (defaultCpu != 0.0)
         cpuDefaultStr = safe_convert::numberToString(defaultCpu);
      ResourceLimit cpuResourceLimit(ResourceLimit::Type::CpuCount, cpuLimitStr, cpuDefaultStr);
      resourceLimits->push_back(cpuResourceLimit.toJson());

      std::string memoryLimitStr, memoryDefaultStr;
      double memoryLimit = instance->userProfiles_->memoryLimit(groups, username);
      double defaultMemory = instance->userProfiles_->memoryLimit(groups, username);
      if (memoryLimit != 0.0)
         memoryLimitStr = safe_convert::numberToString(memoryLimit);
      if (defaultMemory != 0.0)
         memoryDefaultStr = safe_convert::numberToString(defaultMemory);
      ResourceLimit memoryResourceLimit(ResourceLimit::Type::Memory, memoryLimitStr, memoryDefaultStr);
      resourceLimits->push_back(memoryResourceLimit.toJson());

      instance->comms_->sendResponse(ClusterInfoResponse(
         requestId,
         instance->nextResponseId(),
         false,
         *queues,
         json::Array(),
         *resourceLimits));
   };

   callbacks.onStderr = [](ProcessOperations&, const std::string& errOutput)
   {
      util::debugLog([=]() { return errOutput; });
   };

   Error error = command_utils::runCommandAsync(
      supervisor_,
      kSlurmPartitionsCmd,
      username,
      callbacks);

   if (error)
      comms_->sendResponse(
         ErrorResponse(
            requestId,
            nextResponseId(),
            error.code().value(),
            error.summary()));
}

void Api::submitJob(uint64_t requestId, const std::string& username, JobPtr pJob)
{
   std::vector<group::Group> groups;
   if (!getUserGroups(requestId, username, &groups))
      return;

   double cpuLimit = userProfiles_->cpuLimit(groups, username);
   double memoryLimit = userProfiles_->memoryLimit(groups, username);

   bool cpuLimitSpecified = false;
   bool memoryLimitSpecified = false;

   // check to ensure requested cpu and memory limits are within permissable range
   for (const ResourceLimit& limit : pJob->resourceLimits)
   {
      if (limit.type == ResourceLimit::Type::CpuCount)
      {
         if (!validateLimit(requestId, cpuLimit, limit.value, "CPU"))
            return;

         cpuLimitSpecified = true;
      }
      else if (limit.type == ResourceLimit::Type::Memory)
      {
         if (!validateLimit(requestId, memoryLimit, limit.value, "Memory"))
            return;

         memoryLimitSpecified = true;
      }
   }

   // stamp default limits if none were specified
   if (!cpuLimitSpecified)
   {
      double defaultCpu = userProfiles_->defaultCpu(groups, username);
      if (defaultCpu != 0.0)
      {
         pJob->resourceLimits.emplace_back(ResourceLimit::Type::CpuCount,
                                           safe_convert::numberToString(defaultCpu));
      }
   }

   if (!memoryLimitSpecified)
   {
      double defaultMemory = userProfiles_->defaultMemory(groups, username);
      if (defaultMemory != 0)
      {
         pJob->resourceLimits.emplace_back(ResourceLimit::Type::Memory,
                                           safe_convert::numberToString(defaultMemory));
      }
   }

   // set submission time of the job
   // this will eventually be overwritten when Slurm receives it
   // but we stamp this here so we have an initial value
   pJob->submissionTime = boost::posix_time::microsec_clock::universal_time();

   boost::shared_ptr<SlurmJob> slurmJob = boost::make_shared<SlurmJob>();
   jobToSlurmJobObject(pJob, username != pJob->user, slurmJob.get());

   // Set up callbacks for submitting the job.
   ProcessCallbacks callbacks;
   callbacks.onStdout = [pJob, username](ProcessOperations&, const std::string& output)
   {
      static const boost::regex expr("^(\\d+)\n?$");
      boost::smatch match;
      if (boost::regex_search(output, match, expr) && (match.size() == 2))
         pJob->id = std::string(match[1].first, match[1].second);
      else
      {
         std::string message =
            "Unexpected response for job " +
            pJob->name +
            " submitted " +
            (pJob->user.empty() ? "by " + username: "on behalf of " + pJob->user) +
            " from Slurm: \"" +
            output +
            "\".";
         util::debugLog([message]() { return message; });
      }
   };

   boost::shared_ptr<std::string> invalidRequestErr = boost::make_shared<std::string>();
   callbacks.onStderr = [pJob, username, invalidRequestErr](ProcessOperations&, const std::string& output)
   {
      std::string message =
         "An error occurred when submitting job " +
         pJob->name +
         " for " +
         (pJob->user.empty() ? username : pJob->user) +
         ": \"" +
         output +
         "\".";
      util::debugLog([message]() { return message; });

      *invalidRequestErr = output;
   };

   SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());
   callbacks.onExit = [instance, pJob, slurmJob, requestId, invalidRequestErr](int exitCode)
   {
      if (exitCode != 0)
      {
         std::string argsList = "[";
         for (std::string arg: slurmJob->sbatchArgs)
         {
            if (argsList == "[")
               argsList = "[" + arg;
            else
               argsList += ", " + arg;
         }
         argsList += "]";
         std::string message =
            kSlurmSubmitJobCmd " with arguments " +
            argsList +
            " and input \"" +
            slurmJob->stdIn +
            "\" exited with code " +
            safe_convert::numberToString(exitCode) +
            ".";
         util::debugLog([message]() { return  message; });

         if (!invalidRequestErr->empty())
         {
            instance->comms_->sendResponse(
               ErrorResponse(
                  requestId,
                  instance->nextResponseId(),
                  ResponseError::InvalidRequest,
                  *invalidRequestErr));
         }
         else
         {
            instance->comms_->sendResponse(
               ErrorResponse(
                  requestId,
                  instance->nextResponseId(),
                  ResponseError::UnknownError,
                  "Job submission failed with exit code " + safe_convert::numberToString(exitCode)));
         }
         return;
      }

      if (pJob->id.empty())
      {
         instance->comms_->sendResponse(
            ErrorResponse(
               requestId,
               instance->nextResponseId(),
               ResponseError::UnknownError,
               "Unable to parse job ID from job submission response."));
         return;
      }

      instance->comms_->sendResponse(
         JobStateResponse(requestId, instance->nextResponseId(), pJob->toJson()));
   };

   Error error = command_utils::runCommandAsync(
      supervisor_,
      kSlurmSubmitJobCmd,
      username,
      callbacks,
      "",
      "",
      slurmJob->stdIn,
      slurmJob->sbatchArgs);

   if (error)
     comms_->sendResponse(
        ErrorResponse(
           requestId,
           nextResponseId(),
           error.code().value(),
           error.summary()));
}

Error Api::bootstrap()
{
   // TODO: change this to pull down all jobs synchronously.
   ProcessResult result;
   Error error = command_utils::runCommand("sinfo", options().slurmServiceUser(), &result);
   if (error)
   {
      LOG_ERROR_MESSAGE("Unable to reach the slurm cluster. Please check that slurmctl is running "
                        "and that the server (or SSH user, if using SSH) user has permission to run "
                        "slurm commands.");
      return error;
   }

   if (result.exitStatus != 0)
   {
      LOG_ERROR_MESSAGE("Slurm command 'sinfo' exited with non-zero code: " +
                        safe_convert::numberToString(result.exitStatus) +
                        ". Please check that slurmctl is running.");
      return systemError(boost::system::errc::protocol_error, ERROR_LOCATION);
   }

   return Success();
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio