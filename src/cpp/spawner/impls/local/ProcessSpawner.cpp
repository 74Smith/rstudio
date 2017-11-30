/*
 * ProcessSpawner.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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
#include <core/system/ShellUtils.hpp>
#include <core/StringUtils.hpp>

#include "Constants.hpp"
#include "ProcessSpawner.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

using namespace core;
using namespace core::system;

std::string ProcessSpawner::createSandboxLaunchProfile(const std::string& username,
                                                       const std::string& password)
{
   // create a launch profile for invoking the sandbox
   // the launch profile is needed to specify various options to rsandbox
   r_util::SessionLaunchProfile profile;
   profile.context.username = username;
   profile.password = password;

   // serialize to json
   json::Object profileJson = r_util::sessionLaunchProfileToJson(profile);
   return json::write(profileJson);
}

std::vector<std::string> ProcessSpawner::buildSandboxArgs(const std::string& command,
                                                          const std::vector<std::string>& args,
                                                          const std::string& username)
{
   std::string empty;
   return buildSandboxArgs(command, args, username, empty, empty, empty, empty, std::vector<Mount>());
}

std::vector<std::string> ProcessSpawner::buildSandboxArgs(const std::string& command,
                                                          const std::vector<std::string>& args,
                                                          const std::string& username,
                                                          const std::string& stdoutFile,
                                                          const std::string& stderrFile,
                                                          const std::string& workingDirectory,
                                                          const std::string& pamProfile,
                                                          const std::vector<Mount>& mounts)
{
   // run the command through the shell
   std::string sandboxCommand = "/bin/sh";

   // rebuild the args since bash expects one quoted argument to be supplied
   std::string argsStr = boost::algorithm::join(args, " ");
   std::string shellCommand = command + " " + argsStr;

   // redirect stdout/stderr streams
   if (!stdoutFile.empty())
      shellCommand += " > " + shell_utils::escape(stdoutFile);

   if (!stderrFile.empty())
      shellCommand += " 2> " + shell_utils::escape(stderrFile);

   // construct all sandbox options
   std::vector<std::string> sandboxArgs;
   if (!username.empty())
   {
      sandboxArgs.push_back("--username");
      sandboxArgs.push_back(username);
   }

   if (!workingDirectory.empty())
   {
      sandboxArgs.push_back("--workingdir");
      sandboxArgs.push_back(workingDirectory);
   }

   if (!pamProfile.empty())
   {
      sandboxArgs.push_back("--pam-profile");
      sandboxArgs.push_back(pamProfile);
   }

   std::string mountOpts;
   for(const Mount& mount : mounts)
   {
      mountOpts += "--mount " + mount.source + ":" + mount.target;
      if (mount.readOnly)
         mountOpts += ":ro ";
   }

   if (!mountOpts.empty())
      sandboxArgs.push_back(mountOpts);

   // add shell command and args to sandbox args
   sandboxArgs.push_back(sandboxCommand);
   sandboxArgs.push_back("-c");
   sandboxArgs.push_back(shellCommand);

   return sandboxArgs;
}

Error ProcessSpawner::runCommand(const std::string& command, const std::vector<std::string>& args,
                                 const std::string& username, ProcessResult* pResult)
{
   // format the command and arguments how rsandbox expects them
   std::vector<std::string> sandboxArgs = buildSandboxArgs(command, args, username);

   // create a launch profile, which is required by rsandbox to supply various options
   // since we are not using pam profiles for running a simple command, use an empty password
   std::string launchProfile = createSandboxLaunchProfile(username, std::string());

   // spawn a synchronous rsandbox child process
   ProcessOptions options;
   options.threadSafe = true;
   core::system::SyncChildProcess child(kSandboxPath, sandboxArgs, options);

   // run the child and write the launch profile to stdin
   Error error = child.run(launchProfile, pResult);
   if (error)
      return error;

   return Success();
}

Error ProcessSpawner::runCommand(const std::string& command, const std::string& username,
                                 ProcessResult* pResult)
{
   return runCommand(command, std::vector<std::string>(), username, pResult);
}

Error ProcessSpawner::runCommandAsync(AsioProcessSupervisor& supervisor,
                                      const std::string& command, const std::vector<std::string>& args,
                                      const std::string& username, const std::string& stdoutFile,
                                      const std::string& stderrFile, const std::string& workingDirectory,
                                      const std::string& pamProfile, const std::string& password,
                                      const std::vector<Mount>& mounts, const ProcessCallbacks& callbacks,
                                      boost::shared_ptr<AsioAsyncChildProcess>* pChild)
{
   // format the command and arguments how rsandbox expects them
   std::vector<std::string> sandboxArgs = buildSandboxArgs(command, args, username, stdoutFile, stderrFile,
                                                           workingDirectory, pamProfile, mounts);

   // create a launch profile, which is required by rsandbox to supply various options
   std::string launchProfile = createSandboxLaunchProfile(username, password);

   // spawn an asynchronous rsandbox child process
   ProcessOptions options;
   options.threadSafe = true;

   boost::shared_ptr<AsioAsyncChildProcess> child;
   Error error = supervisor.runProgram(kSandboxPath, sandboxArgs, options, callbacks, &child);
   if (error)
      return error;

   // write launch profile to stdin
   error = child->writeToStdin(launchProfile, true);
   if (error)
      return error;

   if (pChild)
      *pChild = child;

   return Success();
}

Error ProcessSpawner::runCommandAsync(AsioProcessSupervisor& supervisor,
                                      const std::string& command,
                                      const std::string& username,
                                      const ProcessCallbacks& callbacks,
                                      boost::shared_ptr<AsioAsyncChildProcess>* pChild)
{
   std::string empty;
   return runCommandAsync(supervisor, command, std::vector<std::string>(), username, empty, empty, empty,
                          empty, empty, std::vector<Mount>(), callbacks, pChild);
}

Error ProcessSpawner::terminateAsyncChild(const std::string &username,
                                          const boost::shared_ptr<AsioAsyncChildProcess> &child)
{
   // terminate the child by shelling out and invoking the kill command
   // this must be done instead of simply calling terminate on the child object
   // because we are running as an unprivileged user and the child process(es)
   // are running as the impersonated user - on must Posix implementations,
   // the parent is not allowed to send the kill command directly
   // unless the real user ids match, which they do not in this case

   std::vector<ProcessInfo> children;
   Error error = core::system::getChildProcesses(child->pid(), &children);
   if (error)
      return error;

   // build a string of pids to kill
   std::string pids = safe_convert::numberToString(child->pid()) + " ";
   for (const ProcessInfo& info : children)
   {
      pids += safe_convert::numberToString(info.pid) + " ";
   }
   pids = string_utils::trimWhitespace(pids);

   // kill them
   ProcessResult result;
   error = runCommand("kill " + pids, username, &result);
   if (error)
      return error;

   if (result.exitStatus != 0)
      return systemError(result.exitStatus, "Could not kill processes: " + pids, ERROR_LOCATION);

   return Success();
}

} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio
