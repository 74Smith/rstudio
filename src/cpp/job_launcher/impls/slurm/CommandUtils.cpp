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

#include "CommandUtils.hpp"

#include <core/system/PosixUser.hpp>

#include "Constants.hpp"
#include "Options.hpp"
#include "SlurmCommand.hpp"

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
getUserHomeDir(const std::string& username, FilePath* pHomeDir)
{
   User userDetails;
   Error error = userFromUsername(username, &userDetails);
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   FilePath homeDir(userDetails.homeDirectory);
   if (!homeDir.exists())
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "Failed to find home directory for user " + username,
                         ERROR_LOCATION);

   *pHomeDir = homeDir;
   return Success();
}

Error
doBuildSshCommand(const std::string& command,
                  const std::string& username,
                  const std::string& runAsUser,
                  const std::vector<std::string>& arguments,
                  std::string* sshCommand)
{
   const Options& opts = options();
   const std::string empty;
   const std::string& destUser = (username == runAsUser) ? empty : username;
   std::string keyPath = opts.sshKeyPath();

   if (!opts.runSshAsRoot())
   {
      FilePath homeDir;
      Error error = getUserHomeDir(runAsUser, &homeDir);
      if (error)
         return error;
      keyPath = homeDir.childPath(keyPath).absolutePath();
   }

   *sshCommand = process_spawning::buildSshCommand(
      opts.sshCommand(),
      command,
      arguments,
      opts.sshHost(),
      keyPath,
      opts.sshPort(),
      destUser);

   return Success();
}

void getUsers(const std::string& username, std::string* realUser, std::string* runAsUser)
{
   const Options& opts = options();
   *realUser = (username == "*") ? opts.slurmServiceUser() : username;
   *runAsUser = (opts.useSSH() && opts.runSshAsRoot()) ? opts.rootUser() : *realUser;
}

} // anonymous namespace

Error
runCommand(const std::string& command,
           const std::string& username,
           ProcessResult* pResult)
{
   return runCommand(command, username, std::vector<std::string>(), pResult);
}

Error
runCommand(const std::string& command,
           const std::string& username,
           const std::vector<std::string>& arguments,
           core::system::ProcessResult* pResult)
{
   const Options& opts = options();
   std::string realUser, runAsUser;
   getUsers(username, &realUser, &runAsUser);

   if (opts.useSSH())
   {
      std::string sshCommand;
      Error error = doBuildSshCommand(command, realUser, runAsUser, arguments, &sshCommand);
      if (error)
         return error;

      return process_spawning::runCommand(
         sshCommand,
         runAsUser,
         pResult);
   }
   else
   {
      return process_spawning::runCommand(command, arguments, realUser, pResult);
   }
}

Error
runCommandAsync(AsioProcessSupervisor& supervisor,
                const SlurmCommand& slurmCommand,
                const std::string& username,
                const ProcessCallbacks& callbacks,
                boost::shared_ptr<AsioAsyncChildProcess>* pChild)
{
   return runCommandAsync(
      supervisor,
      slurmCommand,
      username,
      std::vector<std::pair<std::string, std::string> >(),
      callbacks,
      pChild);
}

Error
runCommandAsync(AsioProcessSupervisor& supervisor,
                const SlurmCommand& slurmCommand,
                const std::string& username,
                const std::vector<std::pair<std::string, std::string> >& environment,
                const ProcessCallbacks& callbacks,
                boost::shared_ptr<AsioAsyncChildProcess>* pChild)
{
   const Options& opts = options();
   const std::string empty;
   std::string processedCommand = slurmCommand.cmd;

   std::string realUser, runAsUser;
   getUsers(username, &realUser, &runAsUser);
   std::string workingDir = "";
   // We might need to copy and modify the environment.
   std::vector<std::pair<std::string, std::string>> envCopy;

   if (opts.useSSH())
   {
      Error error = doBuildSshCommand(
         slurmCommand.cmd,
         realUser,
         runAsUser,
         slurmCommand.args,
         &processedCommand);
      if (error)
         return error;
   }
   else
   {
      FilePath realUserHome;
      Error error = getUserHomeDir(realUser, &realUserHome);
      if (error)
         return error;
      workingDir = realUserHome.absolutePath();

      // Copy and modify the environment
      envCopy = environment;
      envCopy.push_back(std::make_pair("HOME", workingDir));
   }

   return process_spawning::runCommandAsync(
      supervisor,
      true,
      processedCommand,
      opts.useSSH() ? std::vector<std::string>() : slurmCommand.args,
      slurmCommand.stdin,
      envCopy.empty() ? environment : envCopy,
      runAsUser,
      empty,
      empty,
      workingDir,
      empty,
      empty,
      std::vector<Mount>(),
      callbacks,
      pChild);
}

} // namespace command_utils
} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
