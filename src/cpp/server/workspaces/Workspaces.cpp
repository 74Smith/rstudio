/*
 * Workspaces.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include "Workspaces.hpp"

#include <shared_core/Error.hpp>
#include <core/system/Environment.hpp>

#include <session/SessionWorkspaces.hpp>
#include <server_core/sessions/SessionLocalStreams.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

#include <server/jupyter/Jupyter.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerSessionManager.hpp>
#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/vscode/VSCode.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>

#include <core/activation/Activation.hpp>

#include "../ServerUserProfiles.hpp"
#include "../ServerJobLauncher.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace workspaces {

namespace {

void sessionProfileFilter(core::r_util::SessionLaunchProfile* pProfile)
{
   // if this is a request for a workspaces url
   if (pProfile->context.scope == session::workspaces::workspacesSessionScope())
   {
      // use the rworkspaces binary rather than the rsession binary
      pProfile->executablePath =
                    getServerPathOption(kServerWorkspacesPath).getAbsolutePath();

      // strip the command line
      pProfile->config.args.clear();

      // forward the www path argument
      pProfile->config.args.push_back(
         std::make_pair("--" kWorkspacesWwwPath,
                 getServerPathOption(kWorkspacesWwwPath).getAbsolutePath())
      );

      // forward the frame origin
      pProfile->config.args.push_back(
         std::make_pair("--" kWwwFrameOrigin,
                 options().wwwFrameOrigin())
      );

      // let the workspaces server know whether to resolve shared projects
      pProfile->config.args.push_back(
         std::make_pair("--" kServerProjectSharing,
                 getServerStringOption(kServerProjectSharing))
      );

      // launcher sessions enabled
      pProfile->config.args.push_back(
         std::make_pair("--" kLauncherSessionsEnabled,
                 job_launcher::launcherSessionsEnabled() ? "1" : "0")
      );

      // launcher jobs enabled
      pProfile->config.args.push_back(
         std::make_pair("--launcher-jobs-enabled",
                 job_launcher::launcherJobsEnabled(job_launcher::JobsEnabledCheck::CHECK_LICENSE) ? "1" : "0")
      );

      // Jupyter integration
      pProfile->config.args.push_back(
         std::make_pair("--jupyter-labs-enabled", jupyter::options().labsEnabled() ? "1" : "0"));
      pProfile->config.args.push_back(
         std::make_pair("--jupyter-notebooks-enabled", jupyter::options().notebooksEnabled() ? "1" : "0"));

      // additional workbenches
      pProfile->config.args.push_back(
         std::make_pair("--vscode-enabled", vscode::options().enabled() ? "1" : "0"));

      if (vscode::options().enabled())
      {
         // code-server user data directory - needed for settings initialization
         std::string userDataDir = vscode::options().userDataDir();
         if (!userDataDir.empty())
         {
            pProfile->config.args.push_back(
                     std::make_pair("--code-server-user-data-dir", userDataDir));
         }
      }

      // determine the limit of sessions
      using namespace user_profiles;
      UserProfile profile = profileForUser(pProfile->context.username);
      int sessionLimit = profile.sessionLimit != boost::none ? profile.sessionLimit.get() : 0;
      pProfile->config.args.push_back(
         std::make_pair("--session-limit", boost::lexical_cast<std::string>(sessionLimit))
      );
   }

   // for both rworkspaces and rsession set an environment variable indicating
   // whether support for user home pages is enabled
   if (getServerBoolOption(kServerUserHomePage))
   {
      core::system::setenv(&(pProfile->config.environment),
                           kRStudioUserHomePage, "1");
   }
}

} // anonymous namespace


Error initialize()
{
   // workspaces functionality disabled in server offline mode
   if (!server::options().serverOffline() && getServerBoolOption(kServerMultiSession))
   {
      // proxy /workspaces through to user owned rworkspaces executable
      uri_handlers::add(
         kWorkspacesPath,
         auth::secureAsyncHttpHandler(session_proxy::proxyContentRequest, true, false));

      // session profile filter to change the target executable whenever
      // a request for workspacesSessionScope comes through
      sessionManager().addSessionLaunchProfileFilter(sessionProfileFilter);
   }

   return Success();
}

void sendMethodToWorkspaces(
   boost::asio::io_service& ioService,
   const std::string& username,
   const std::string& method,
   const core::json::Value& params,
   core::http::ResponseHandler responseHandler,
   core::http::ErrorHandler errorHandler,
   core::http::ChunkHandler chunkHandler)
{
   using namespace rstudio::core;
   r_util::SessionContext context = session::workspaces::workspacesSessionContext(username);
   // determine path to user workspaces stream
   std::string streamFile = r_util::sessionContextFile(context);
   FilePath streamPath = server_core::sessions::local_streams::streamPath(streamFile);

   // TODO: do we want the /workspaces prefix here like the others or maybe some other prefix since this is only used for internally generated requests right now
   server_core::sessions::sendMethodToSession(streamPath, "/workspaces/rpc/", ioService, method, params,
                       responseHandler, errorHandler, chunkHandler, std::string());
}


} // namespace workspaces
} // namespace server
} // namespace rstudio

