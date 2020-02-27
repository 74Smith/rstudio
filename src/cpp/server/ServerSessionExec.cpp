/*
 * ServerSessionExec.cpp
 *
 * Copyright (C) 2009-20 by RStudio, PBC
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

#include "ServerSessionExec.hpp"

#include <core/SocketRpc.hpp>

#include <server/jupyter/JupyterOptions.hpp>
#include <server/vscode/VSCodeOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPaths.hpp>
#include <server/ServerSessionManager.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace session_exec {

namespace {

void sessionProfileFilter(core::r_util::SessionLaunchProfile* pProfile)
{
   // Jupyter session setup
   if (pProfile->context.scope.isJupyter())
   {
      std::string execCommand = jupyter::options().jupyterExe();
      pProfile->config.environment.push_back(
         std::make_pair("JUPYTER_EXEC_COMMAND", execCommand));

      std::string profileOptions;

      bool noProfile = jupyter::options().sessionNoProfile();
      if (noProfile)
         profileOptions += "--noprofile --norc";

      pProfile->config.environment.push_back(
         std::make_pair("JUPYTER_PROFILE_OPTIONS", profileOptions));

      return;
   }

   // VSCode session setup
   if (pProfile->context.scope.isVSCode())
   {
      std::string execCommand = vscode::options().exe();
      pProfile->config.environment.push_back(
         std::make_pair("VSCODE_EXEC_COMMAND", execCommand));

      std::string profileOptions;

      bool noProfile = vscode::options().sessionNoProfile();
      if (noProfile)
         profileOptions += "--noprofile --norc";

      pProfile->config.environment.push_back(
         std::make_pair("VSCODE_PROFILE_OPTIONS", profileOptions));

      return;
   }

   // R session setup
   std::string execCommand = getServerStringOption(kRSessionExecCommand);
   if (!execCommand.empty())
   {
      pProfile->config.environment.push_back(
         std::make_pair("RSESSION_EXEC_COMMAND", execCommand));
   }

   std::string profileOptions;

   bool noProfile = getServerBoolOption(kRSessionNoProfile);
   if (noProfile)
      profileOptions += "--noprofile --norc";

   pProfile->config.environment.push_back(
      std::make_pair("RSESSION_PROFILE_OPTIONS", profileOptions));

   bool diagnosticsEnabled = getServerBoolOption(kRSessionDiagnosticsEnabled);
   if (diagnosticsEnabled)
   {
      pProfile->config.environment.push_back(
         std::make_pair("RSESSION_DIAGNOSTICS_ENABLED", "1"));

      // get the user-specified directory override for diagnostics
      FilePath diagnosticsDir = getServerPathOption(kRSessionDiagnosticsDir);
      if (!diagnosticsDir.exists())
      {
         // if it does not exist attempt to create it
         Error error = diagnosticsDir.ensureDirectory();
         if (error)
         {
            // if we could not create it we will set it to the default tmp dir
            LOG_ERROR(error);
            diagnosticsDir = FilePath("/tmp");
         }
         else
         {
            // if we created the dir, attempt to give it full permissions so everyone can read/write/execute
            // even if we cannot change the file permissions ourselves, we will trust that admin
            // that the users who need to write to it can write to it
            error = diagnosticsDir.changeFileMode(FileMode::ALL_READ_WRITE_EXECUTE);
            if (error)
               LOG_ERROR(error);
         }
      }

      // make a unique file that is per session (in multi-session mode) or per user (single session mode)
      std::string filePart = pProfile->context.username;
      if (!pProfile->context.scope.id().empty())
         filePart += ("-" + pProfile->context.scope.id());
      FilePath diagnosticsFile = diagnosticsDir.completeChildPath("rsession-diagnostics-" + filePart + ".log");
      pProfile->config.environment.push_back(
         std::make_pair("RSESSION_DIAGNOSTICS_FILE", diagnosticsFile.getAbsolutePath()));

      // override libSegFault.so path if specified
      FilePath libSegFault = getServerPathOption(kRSessionDiagnosticsLibSegFault);
      if (!libSegFault.isEmpty())
      {
         pProfile->config.environment.push_back(
            std::make_pair("RSESSION_DIAGNOSTICS_LIBSEGFAULT", libSegFault.getAbsolutePath()));

         if (!libSegFault.exists())
         {
            LOG_WARNING_MESSAGE("Could not find libSegFault.so at " + libSegFault.getAbsolutePath() +
                                ". Backtrace information may not be captured.");
         }
      }

      bool straceEnabled = getServerBoolOption(kRSessionDiagnosticsStraceEnabled);
      if (straceEnabled)
      {
         pProfile->config.environment.push_back(
            std::make_pair("RSESSION_DIAGNOSTICS_STRACE_ENABLED", "1"));
      }
   }

   // export important path variables
   pProfile->config.environment.push_back(
            std::make_pair(kSessionTmpDirEnvVar, sessionTmpDir().getAbsolutePath()));
   pProfile->config.environment.push_back(
            std::make_pair(kServerTmpDirEnvVar, serverTmpDir().getAbsolutePath()));
   pProfile->config.environment.push_back(
            std::make_pair(kServerLocalSocketPathEnvVar, serverLocalSocketPath().getAbsolutePath()));
   pProfile->config.environment.push_back(
            std::make_pair(kMonitorSocketPathEnvVar, monitorSocketPath().getAbsolutePath()));
   pProfile->config.environment.push_back(
            std::make_pair(kServerRpcSocketPathEnvVar, serverRpcSocketPath().getAbsolutePath()));

}

} // anonymous namespace


Error initialize()
{
   sessionManager().addSessionLaunchProfileFilter(sessionProfileFilter);
   return Success();
}

} // namespace session_exec
} // namespace server
} // namespace rstudio
