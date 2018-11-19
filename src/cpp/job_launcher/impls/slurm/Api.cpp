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

#include <boost/algorithm/string.hpp>

#include <core/SafeConvert.hpp>

#include <impls/ProcessSpawning.hpp>

#include <launcher/Util.hpp>

#include "Api.hpp"
#include "CommandUtils.hpp"
#include "Constants.hpp"
#include "Options.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

Api::Api(core::system::AsioProcessSupervisor& supervisor,
         const boost::shared_ptr<IFrameworkCommunicator> comms) :
    ApiBase(comms),
    supervisor_(supervisor),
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
   boost::shared_ptr<json::Array> queues(new json::Array());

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

   callbacks.onExit = [this, requestId, queues](int exitCode)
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
               "Could not retrieve slurm partitions."));
         return;
      }

      // Populate the resource limits.
      json::Array resourceLimits;

      comms_->sendResponse(ClusterInfoResponse(
         requestId,
         nextResponseId(),
         false,
         *queues,
         json::Array(),
         resourceLimits));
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