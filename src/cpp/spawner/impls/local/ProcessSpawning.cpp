/*
 * ProcessSpawning.cpp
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

#include <signal.h>

#include <boost/algorithm/string.hpp>

#include <core/SafeConvert.hpp>
#include <core/StringUtils.hpp>
#include <core/system/Environment.hpp>
#include <core/system/ShellUtils.hpp>

#include <spawner/Util.hpp>

#include "Constants.hpp"
#include "ProcessSpawning.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {
namespace process_spawning {

using namespace core;
using namespace core::system;

namespace {

bool s_unprivilegedMode = false;
std::string s_sandboxPath = kDefaultSandboxPath;

class MountArgVisitor : public boost::static_visitor<std::string>
{
public:
   std::string operator()(const HostMount& mount) const
   {
      return mount.path;
   }

   std::string operator()(const NfsMount& mount) const
   {
      return std::string();
   }
};

std::string literalQuote(const std::string& arg)
{
   boost::regex pattern("'");
   return "'" + boost::regex_replace(arg, pattern, "'\\\\''") + "'";
}

std::string createSandboxLaunchProfile(const std::string& username,
                                       const std::string& password = std::string(),
                                       const std::string& stdin = std::string())
{
   // create a launch profile for invoking the sandbox
   // the launch profile is needed to specify various options to rsandbox
   r_util::SessionLaunchProfile profile;
   profile.context.username = username;
   profile.password = password;
   profile.config.stdInput = stdin;

   // serialize to json
   json::Object profileJson = r_util::sessionLaunchProfileToJson(profile);
   return json::write(profileJson);
}

std::vector<std::string> buildSandboxArgs(bool isShellCommand,
                                          const std::string& command,
                                          std::vector<std::string> args,
                                          const std::string& username,
                                          const std::string& stdoutFile,
                                          const std::string& stderrFile,
                                          const std::string& workingDirectory,
                                          const std::string& pamProfile,
                                          const std::vector<Mount>& mounts)
{
   // run the command through the shell
   std::string sandboxCommand = "/bin/sh";

   // if this is not a shell command, we need to properly quote the arguments ourselves
   // since all commands are run through the shell
   if (!isShellCommand)
   {
      for (std::string& arg : args)
         arg = literalQuote(arg);
   }

   // rebuild the args since bash expects one quoted argument to be supplied
   std::string argsStr = boost::algorithm::join(args, " ");

   std::string shellCommand = command + " " + argsStr;

   // redirect stdout/stderr streams
   bool redirectStdOut = false, redirectStdErr = false, redirectStdErrToStdOut = false;

   if (!stdoutFile.empty())
      redirectStdOut = true;

   if (!stderrFile.empty())
   {
      redirectStdErr = true;
      redirectStdErrToStdOut = (stderrFile == stdoutFile);
   }

   // if this is a shell command and we are redirecting the output, wrap everything in ()
   // this will make sure any compound statements are properly redirected
   if (isShellCommand &&
       (redirectStdOut || redirectStdErr || redirectStdErrToStdOut))
   {
      shellCommand = "(" + shellCommand + ")";
   }

   if (redirectStdOut)
      shellCommand += " > " + shell_utils::escape(stdoutFile);

   if (redirectStdErrToStdOut)
      shellCommand += " 2>&1";
   else if (redirectStdErr)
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

   for (const Mount& mount : mounts)
   {
      sandboxArgs.push_back("--mount");

      std::string path = boost::apply_visitor(MountArgVisitor(), mount.mount);
      std::string mountStr = path + ":" + mount.mountPath;
      if (mount.readOnly)
         mountStr += ":ro";

      sandboxArgs.push_back(mountStr);
   }

   if (s_unprivilegedMode)
      sandboxArgs.push_back("--unprivileged");

   // add shell command and args to sandbox args
   sandboxArgs.push_back(sandboxCommand);
   sandboxArgs.push_back("-c");
   sandboxArgs.push_back(shellCommand);

   return sandboxArgs;
}

std::vector<std::string> buildSandboxArgs(const std::string& command,
                                          const std::vector<std::string>& args,
                                          const std::string& username)
{
   std::string empty;
   return buildSandboxArgs(true, command, args, username, empty, empty, empty, empty, std::vector<Mount>());
}

void logProcessSpawn(const std::vector<std::string>& sandboxArgs,
                     const std::string& launchProfile)
{
   util::debugLog([&]()
   {
      std::string argsStr = boost::algorithm::join(sandboxArgs, " ");
      return std::string() +
             "Launching rsandbox.\n" +
             "Args: " + argsStr + "\n" +
             "Launch profile: " + launchProfile;
   });
}

} // anonymous namespace

Error runCommand(const std::string& command, const std::vector<std::string>& args,
                 const std::string& username, ProcessResult* pResult)
{
   // format the command and arguments how rsandbox expects them
   std::vector<std::string> sandboxArgs = buildSandboxArgs(command, args, username);

   // create a launch profile, which is required by rsandbox to supply various options
   std::string launchProfile = createSandboxLaunchProfile(username);


   // spawn a synchronous rsandbox child process
   ProcessOptions options;
   options.threadSafe = true;
   core::system::SyncChildProcess child(s_sandboxPath, sandboxArgs, options);

   // run the child and write the launch profile to stdin
   logProcessSpawn(sandboxArgs, launchProfile);
   Error error = child.run(launchProfile, pResult);
   if (error)
      return error;

   return Success();
}

Error runCommand(const std::string& command, const std::string& username,
                 ProcessResult* pResult)
{
   return runCommand(command, std::vector<std::string>(), username, pResult);
}

Error runCommandAsync(AsioProcessSupervisor& supervisor,
                      bool isShellCommand, const std::string& command,
                      const std::vector<std::string>& args, const std::string& stdin,
                      const std::vector<std::pair<std::string, std::string> >& environment,
                      const std::string& username, const std::string& stdoutFile,
                      const std::string& stderrFile, const std::string& workingDirectory,
                      const std::string& pamProfile, const std::string& password,
                      const std::vector<Mount>& mounts, const ProcessCallbacks& callbacks,
                      boost::shared_ptr<AsioAsyncChildProcess>* pChild)
{
   // format the command and arguments how rsandbox expects them
   std::vector<std::string> sandboxArgs = buildSandboxArgs(isShellCommand, command, args,
                                                           username, stdoutFile, stderrFile,
                                                           workingDirectory, pamProfile, mounts);

   // create a launch profile, which is required by rsandbox to supply various options
   std::string launchProfile = createSandboxLaunchProfile(username, password, stdin);

   // set up process options
   ProcessOptions options;
   options.threadSafe = true;

   // add current PATH to environment if it is not explicitly set
   // users would assume that they have some sort of default PATH to work with
   // if they do not specify it, so we should provide it here
   bool pathSet = false;
   for (const std::pair<std::string, std::string>& pair : environment)
   {
      if (pair.first == "PATH")
      {
         pathSet = true;
         break;
      }
   }

   if (!pathSet)
   {
      std::vector<std::pair<std::string, std::string> > envCopy = environment;
      envCopy.push_back(std::make_pair("PATH", core::system::getenv("PATH")));
      options.environment = envCopy;
   }
   else
   {
      options.environment = environment;
   }

   // spawn an asynchronous rsandbox child process
   boost::shared_ptr<AsioAsyncChildProcess> child;
   logProcessSpawn(sandboxArgs, launchProfile);
   Error error = supervisor.runProgram(s_sandboxPath, sandboxArgs, options, callbacks, &child);
   if (error)
      return error;

   // write launch profile to stdin
   child->asyncWriteToStdin(launchProfile, true);
   if (error)
   {
      // could not write launch profile - ensure that the child is terminated
      Error terminationError = child->terminate();
      if (terminationError)
         LOG_ERROR(terminationError);

      return error;
   }

   if (pChild)
      *pChild = child;

   return Success();
}

Error runCommandAsync(AsioProcessSupervisor& supervisor,
                      const std::string& command,
                      const std::string& username,
                      const ProcessCallbacks& callbacks,
                      boost::shared_ptr<AsioAsyncChildProcess>* pChild)
{
   std::string empty;
   return runCommandAsync(supervisor, true, command, std::vector<std::string>(), empty, Options(), username,
                          empty, empty, empty, empty, empty, std::vector<Mount>(), callbacks, pChild);
}

Error terminateAsyncChild(const std::string& username,
                          const boost::shared_ptr<AsioAsyncChildProcess> &child)
{


   return killProcess(child->pid(), username, SIGTERM);
}

Error killProcess(pid_t pid, const std::string& username, int signal)
{
   // terminate the process by shelling out and invoking the kill command
   // this must be done instead of simply calling terminate on the process object
   // because we are running as an unprivileged user and the child process(es)
   // are running as the impersonated user - on most Posix implementations,
   // the parent is not allowed to send the kill command directly
   // unless the real user ids match, which they do not in this case

   std::vector<ProcessInfo> children;
   Error error = core::system::getChildProcesses(pid, &children);
   if (error)
      return error;

   // build a string of pids to kill
   std::string pids = safe_convert::numberToString(pid) + " ";
   for (const ProcessInfo& info : children)
   {
      pids += safe_convert::numberToString(info.pid) + " ";
   }
   pids = string_utils::trimWhitespace(pids);

   // kill them
   ProcessResult result;
   error = runCommand("kill -s " + safe_convert::numberToString(signal) +
                      " " + pids, username, &result);
   if (error)
      return error;

   // do not error out if there was no process at the time we tried to kill it
   // that just means our child has already exited
   if (result.exitStatus != 0 && result.stdErr.find("No such process") == std::string::npos)
      return systemError(result.exitStatus, "Could not kill processes: " + pids, ERROR_LOCATION);

   return Success();
}

void setUnprivilegedMode(bool unprivileged)
{
   s_unprivilegedMode = unprivileged;
}

void setRsandboxPath(const std::string& path)
{
   s_sandboxPath = path;
}

} // namespace process_spawning
} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio
