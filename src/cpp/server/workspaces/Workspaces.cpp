/*
 * Workspaces.cpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#include <core/Error.hpp>
#include <core/system/Environment.hpp>

#include <session/SessionWorkspaces.hpp>

#include <server/ServerUriHandlers.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerSessionManager.hpp>
#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>

#include "../ServerActivation.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace workspaces {

namespace {

bool launcherSessionsEnabled()
{
   return getServerBoolOption(kLauncherSessionsEnabled) &&
          activation::launcherEnabled();
}

bool launcherJobsEnabled()
{
   if (!activation::launcherEnabled())
      return false;

   if (launcherSessionsEnabled())
   {
      return !getServerStringOption(kLauncherSessionsCallbackAddress).empty();
   }
   else
   {
      // When using regular sessions, only need launcher to be configured
      // in order to support ad-hoc jobs.
      return !getServerStringOption(kLauncherAddress).empty();
   }
}

void sessionProfileFilter(core::r_util::SessionLaunchProfile* pProfile)
{
   // if this is a request for a workspaces url
   if (pProfile->context.scope == session::workspaces::workspacesSessionScope())
   {
      // use the rworkspaces binary rather than the rsession binary
      pProfile->executablePath =
                    getServerPathOption(kServerWorkspacesPath).absolutePath();

      // strip the command line
      pProfile->config.args.clear();

      // forward the www path argument
      pProfile->config.args.push_back(
         std::make_pair("--" kWorkspacesWwwPath,
                 getServerPathOption(kWorkspacesWwwPath).absolutePath())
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
                 launcherSessionsEnabled() ? "1" : "0")
      );

      // launcher jobs enabled
      pProfile->config.args.push_back(
         std::make_pair("--launcher-jobs-enabled",
                 launcherJobsEnabled() ? "1" : "0")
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
         auth::secureAsyncHttpHandler(session_proxy::proxyContentRequest, true));

      // session profile filter to change the target executable whenever
      // a request for workspacesSessionScope comes through
      sessionManager().addSessionLaunchProfileFilter(sessionProfileFilter);
   }

   return Success();
}

} // namespace workspaces
} // namespace server
} // namespace rstudio

