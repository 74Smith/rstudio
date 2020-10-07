/*
* CommandUtils.cpp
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

#include "CommandUtils.hpp"

#include <boost/algorithm/string/replace.hpp>

#include <shared_core/system/User.hpp>

#include "Constants.hpp"
#include "Options.hpp"
#include "SlurmCommand.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {
namespace command_utils {

Error
getUserHomeDir(const std::string& username, FilePath* pHomeDir)
{
   User user;
   Error error = User::getUserFromIdentifier(username, user);
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   FilePath homeDir = user.getHomePath();
   if (!homeDir.exists())
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "Failed to find home directory for user " + username,
                         ERROR_LOCATION);

   *pHomeDir = homeDir;
   return Success();
}

std::string getRealUser(const std::string& username)
{
   const Options& opts = options();
   return (username == "*") ? opts.slurmServiceUser() : username;
}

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
           core::system::ProcessResult* pResult,
           bool logSpawn)
{
   return process_spawning::runCommand(command, arguments, getRealUser(username),  pResult, logSpawn);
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
                boost::shared_ptr<AsioAsyncChildProcess>* pChild,
                bool logSpawn)
{
   const std::string empty;
   std::string processedCommand = slurmCommand.command();

   std::string realUser = getRealUser(username);

   bool userHomeMissing = true;
   std::vector<std::pair<std::string, std::string>> envCopy;
   for (const auto& pair: environment)
   {
      if (pair.first == "HOME")
      {
         userHomeMissing = false;
         break;
      }
   }

   if (userHomeMissing)
   {
      FilePath userHome;
      Error error = getUserHomeDir(realUser, &userHome);
      if (!error)
      {
         // Copy and modify the environment
         envCopy = environment;
         envCopy.emplace_back("HOME", userHome.getAbsolutePath());
      }
   }

   return process_spawning::runCommandAsync(
      supervisor,
      true,
      processedCommand,
      slurmCommand.args(),
      slurmCommand.stdin(),
      envCopy.empty() ? environment : envCopy,
      realUser,
      empty,
      empty,
      empty,
      empty,
      empty,
      std::vector<Mount>(),
      callbacks,
      pChild,
      logSpawn);
}

} // namespace command_utils
} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
