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

#include <boost/algorithm/string/replace.hpp>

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
           core::system::ProcessResult* pResult)
{
   return process_spawning::runCommand(command, arguments, getRealUser(username), pResult);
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
   const std::string empty;
   std::string processedCommand = slurmCommand.command();

   std::string realUser = getRealUser(username);
   FilePath userHome;
   std::string workingDir;
   Error error = getUserHomeDir(realUser, &userHome);
   // I thought about logging this as a debug level message, but it would happen for every service
   // command and there's no way to set the log level to WARNING or something, only OFF or DEBUG.
   std::vector<std::pair<std::string, std::string>> envCopy;
   if (!error)
   {
      workingDir = userHome.absolutePath();

      // Copy and modify the environment
      envCopy = environment;
      envCopy.emplace_back("HOME", workingDir);
   }

   return process_spawning::runCommandAsync(
      supervisor,
      true,
      processedCommand,
      slurmCommand.args(),
      boost::replace_all_copy(slurmCommand.stdin(), "\\", "\\\\"),
      envCopy.empty() ? environment : envCopy,
      realUser,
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
