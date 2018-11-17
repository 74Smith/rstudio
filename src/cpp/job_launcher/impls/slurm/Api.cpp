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
   json::Array queues, resourceLimits;



   ProcessCallbacks callbacks;
   callbacks.onStdout = [&queues](ProcessOperations&, const std::string& output)
   {
      std::vector<std::string> lines;
      boost::split(lines, output, boost::is_any_of("\n"));
      for (std::string line: lines)
      {
         queues.push_back(line);
      }
   };

   callbacks.onExit = [this, requestId, &queues, &resourceLimits](int exitCode)
   {
      util::debugLog([=]() {
         return "sinfo exited with code " +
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

      comms_->sendResponse(ClusterInfoResponse(
         requestId,
         nextResponseId(),
         false, queues,
         json::Array(),
         resourceLimits));
   };

   callbacks.onStderr = [](ProcessOperations&, const std::string& errOutput)
   {
      util::debugLog([=]() { return errOutput; });
   };

   Error error = runCommandAsync("sinfo -ho \"%R\"", username, callbacks);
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
   // First, if ssh is enabled, test that ssh works.
   Error error;

   // TODO: change this to pull down all jobs synchronously.
   ProcessResult result;
   error = runCommand("sinfo", options().slurmServiceUser(), &result);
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

std::string Api::buildSshCommand(const std::string& command, const std::string& username)
{
   return process_spawning::buildSshCommand(
      command,
      options().sshHost(),
      options().sshKeyPath(),
      options().sshPort(),
      username);
}

Error Api::runCommand(const std::string& command,
                      const std::string& username,
                      ProcessResult* pResult)
{
   if (options().useSSH())
   {
      return process_spawning::runCommand(
         buildSshCommand(command, options().runSshAsRoot() ? username : ""),
         options().runSshAsRoot() ? options().rootUser() : username,
         pResult);
   }
   else
   {
      return process_spawning::runCommand(command, username, pResult);
   }
}

Error Api::runCommandAsync(const std::string& command,
                           const std::string& username,
                           const ProcessCallbacks& callbacks,
                           const std::string& stdoutFile,
                           const std::string& stderrFile,
                           boost::shared_ptr<AsioAsyncChildProcess>* pChild)
{
   std::string empty;
   if (options().useSSH())
   {
      return process_spawning::runCommandAsync(
         supervisor_,
         true,
         buildSshCommand(command, options().runSshAsRoot() ? username : empty),
         std::vector<std::string>(),
         empty,
         std::vector<std::pair<std::string, std::string> >(),
         options().runSshAsRoot() ? options().rootUser() : username,
         stdoutFile,
         stderrFile,
         empty,
         empty,
         empty,
         std::vector<Mount>(),
         callbacks,
         pChild);
   }
   else
   {
      return process_spawning::runCommandAsync(
         supervisor_,
         true,
         command,
         std::vector<std::string>(),
         empty,
         std::vector<std::pair<std::string, std::string> >(),
         username,
         stdoutFile,
         stderrFile,
         empty,
         empty,
         empty,
         std::vector<Mount>(),
         callbacks,
         pChild);
   }
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio