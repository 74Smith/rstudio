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
      for (std::string line: lines)
      {
         if (!line.empty())
            queues->push_back(json::Value(line));
      }
   };

   callbacks.onExit = [this, requestId, queues, username](int exitCode)
   {
      util::debugLog([=]() {
         return kSlurmPartitionsCmd " exited with code " +
            safe_convert::numberToString(exitCode) +
            " when attempting to retrieve slurm partitions.";
      });

      if (exitCode)
      {
         comms_->sendResponse(
            ErrorResponse(
               requestId,
               nextResponseId(),
               ResponseError::UnknownError,
               "Could not retrieve slurm partitions. Exit code: " +
                  safe_convert::numberToString(exitCode) +
                  "."));
         return;
      }

      // Populate the resource limits.
      std::vector<group::Group> groups;
      if (!getUserGroups(requestId, username, &groups))
         return;

      boost::shared_ptr<json::Array> resourceLimits = boost::make_shared<json::Array>();

      std::string cpuLimitStr, cpuDefaultStr;
      double cpuLimit = userProfiles_->cpuLimit(groups, username);
      double defaultCpuLimit = userProfiles_->defaultCpu(groups, username);
      if (cpuLimit != 0.0)
         cpuLimitStr = safe_convert::numberToString(cpuLimit);
      if (defaultCpuLimit != 0.0)
         cpuDefaultStr = safe_convert::numberToString(defaultCpuLimit);
      ResourceLimit cpuResourceLimit(ResourceLimit::Type::CpuCount, cpuLimitStr, cpuDefaultStr);
      resourceLimits->push_back(cpuResourceLimit.toJson());

      userProfiles_->memoryLimit(
         groups,
         username,
         [this, resourceLimits, groups, username, requestId, queues](double result)
         {
            std::string memoryLimitStr;
            if (result != 0.0)
               memoryLimitStr = safe_convert::numberToString(result);

            userProfiles_->defaultMemory(
               groups,
               username,
               [this, resourceLimits, groups, username, memoryLimitStr, requestId, queues](double result)
               {
                  std::string memoryDefaultStr;
                  if (result != 0.0)
                     memoryDefaultStr = safe_convert::numberToString(result);

                  ResourceLimit memoryResourceLimit(ResourceLimit::Type::Memory, memoryLimitStr, memoryDefaultStr);
                  resourceLimits->push_back(memoryResourceLimit.toJson());

                  comms_->sendResponse(ClusterInfoResponse(
                     requestId,
                     nextResponseId(),
                     false,
                     *queues,
                     json::Array(),
                     *resourceLimits));
               });
         });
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