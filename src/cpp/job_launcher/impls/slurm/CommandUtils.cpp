/*
* CommandUtils.cpp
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

#include <core/system/PosixUser.hpp>

#include "CommandUtils.hpp"
#include "Constants.hpp"
#include "Options.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;
using namespace rstudio::core::system::user;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {
namespace command_utils {

namespace {

Error
doBuildSshCommand(const std::string& command,
                  const std::string& username,
                  const std::string& runAsUser,
                  std::string* sshCommand)
{
   const Options& opts = options();
   const std::string empty;
   const std::string& destUser = (username == runAsUser) ? empty : username;
   if (opts.sshKeyPath().empty())
   {
      User userDetails;
      Error error = userFromUsername(runAsUser, &userDetails);
      if (error)
      {
         LOG_ERROR(error);
         return error;
      }

      *sshCommand = process_spawning::buildSshCommand(
         command,
         opts.sshHost(),
         FilePath(userDetails.homeDirectory).childPath(kDefaultSshIdFilePostfix).absolutePath(),
         opts.sshPort(),
         destUser);
   }
   else
   {
      *sshCommand = process_spawning::buildSshCommand(
         command,
         opts.sshHost(),
         opts.sshKeyPath(),
         opts.sshPort(),
         destUser);
   }

   return Success();
}

} // anonmyous namespace

Error
runCommand(const std::string& command,
           const std::string& username,
           ProcessResult* pResult)
{
   const Options& opts = options();
   if (opts.useSSH())
   {
      const std::string& runAsUser = opts.runSshAsRoot() ? opts.rootUser() : username;
      std::string sshCommand;
      Error error = doBuildSshCommand(command, username, runAsUser, &sshCommand);
      if (error)
         return error;

      return process_spawning::runCommand(
         sshCommand,
         runAsUser,
         pResult);
   }
   else
   {
      return process_spawning::runCommand(command, username, pResult);
   }
}

Error
runCommandAsync(AsioProcessSupervisor& supervisor,
                const std::string& command,
                const std::string& username,
                const ProcessCallbacks& callbacks,
                const std::string& stdoutFile,
                const std::string& stderrFile,
                boost::shared_ptr<AsioAsyncChildProcess>* pChild)
{
   const Options& opts = options();
   const std::string empty;
   if (opts.useSSH())
   {
      const std::string& runAsUser = opts.runSshAsRoot() ? opts.rootUser() : username;
      std::string sshCommand;
      Error error = doBuildSshCommand(command, username, runAsUser, &sshCommand);
      if (error)
         return error;

      return process_spawning::runCommandAsync(
         supervisor,
         true,
         sshCommand,
         std::vector<std::string>(),
         empty,
         std::vector<std::pair<std::string, std::string> >(),
         runAsUser,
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
         supervisor,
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

} // namespace command_utils
} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio