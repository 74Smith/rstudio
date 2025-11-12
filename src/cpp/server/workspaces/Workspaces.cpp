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

#include <core/SocketRpc.hpp>
#include <core/system/Environment.hpp>
#include <core/system/User.hpp>

#include <session/SessionWorkspaces.hpp>
#include <server_core/sessions/SessionLocalStreams.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>
#include <server_core/sessions/SessionEvents.hpp>

#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerObject.hpp>
#include <server/ServerPaths.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>
#include <server/jupyter/Jupyter.hpp>
#include <server/session/ServerSessionProxy.hpp>
#include <server/session/ServerSessionProxyOverlay.hpp>
#include <server/session/ServerSessionManager.hpp>
#include <server/code_server/CodeServer.hpp>
#include <server/vscode/VSCode.hpp>
#include <server/positron/Positron.hpp>

#include <server/auth/ServerAuthHandlerOverlay.hpp>

#include <core/activation/Activation.hpp>
#include <core/DistributedEvents.hpp>

#include "../ServerUserProfiles.hpp"
#include "../ServerJobLauncher.hpp"
#include "../ServerDistributedEvents.hpp"
#include "../ServerMetrics.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace workspaces {

namespace {

enum UserLimitStatus
{
   USER_LIMIT_UNDER = -1, // under limit
   USER_LIMIT_AT = 0,     // at limit
   USER_LIMIT_OVER = 1    // over limit
};


int userLimitStatus()
{
   UserLimitStatus status = USER_LIMIT_UNDER; // default to under limit
   uint32_t userLimit = core::activation::users();
   if (userLimit > 0) // only check if there is a limit
   {
      size_t activeUsers = 0;
      Error error;
      std::tie(activeUsers, error) = server::auth::handler::overlay::getActiveUserCount();
      if (!error)
      {
         if (activeUsers > userLimit)
            status = USER_LIMIT_OVER; // over limit
         else if (activeUsers == userLimit)
            status = USER_LIMIT_AT;  // at limit
      }
      // If there's an error getting active user count, leave as -1 (under limit)
   }

   return status;
}


void sessionProfileFilter(core::r_util::SessionLaunchProfile* pProfile)
{
   // if this is a request for a workspaces url
   if (pProfile->context.scope == session::workspaces::workspacesSessionScope())
   {
      LOG_DEBUG_MESSAGE("In sessionProfileFilter for workspaces scope");
      // use the rworkspaces binary rather than the rsession binary
      pProfile->executablePath =
                    getServerPathOption(kServerWorkspacesPath).getAbsolutePath();

      // strip the command line
      pProfile->config.args.clear();

      // forward the user limit status
      pProfile->config.args.push_back(
         std::make_pair("--user-limit-status",
                 std::to_string(userLimitStatus()))
      );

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
         std::make_pair("--rstudio-pro-enabled", server::options().getOverlayOption(kRStudioProSessionsEnabled)));
      pProfile->config.args.push_back(
         std::make_pair("--vscode-enabled", vscode::options().enabled() ? "1" : "0"));
      pProfile->config.args.push_back(
         std::make_pair("--positron-enabled", positron::options().enabled() ? "1" : "0" ));
		 
      if (vscode::options().enabled())
      {
         pProfile->config.args.push_back(
            std::make_pair("--clear-vscode-db-on-logout", vscode::options().clearBrowserState() ? "1" : "0"));
         pProfile->config.args.push_back(
            std::make_pair("--vscode-session-timeout-kill-hours", std::to_string(vscode::options().sessionTimeoutKillHours())));

         // locate profile dir for user   
         FilePath profileDir;
         core::system::User user;
         Error error = core::system::getUserFromUsername(pProfile->context.username, user);
         if (error)
         {
            LOG_ERROR(error);
         }
         else
         {
            code_server::getProfileDirForUser(user, vscode::options().profileDirs(), &profileDir);
            pProfile->config.args.push_back(
               std::make_pair("--vscode-profile-dir", profileDir.getAbsolutePath()));
         }
      }

      if (positron::options().enabled())
      {
         pProfile->config.args.push_back(
             std::make_pair("--positron-session-timeout-kill-hours", std::to_string(positron::options().sessionTimeoutKillHours())));

         pProfile->config.args.push_back(
            std::make_pair("--clear-positron-db-on-logout", positron::options().clearBrowserState() ? "1" : "0"));

         // locate profile dir for user   
         FilePath profileDir;
         core::system::User user;
         Error error = core::system::getUserFromUsername(pProfile->context.username, user);
         if (error)
         {
            LOG_ERROR(error);
         }
         else
         {
            code_server::getProfileDirForUser(user, positron::options().profileDirs(), &profileDir);
            pProfile->config.args.push_back(
               std::make_pair("--positron-profile-dir", profileDir.getAbsolutePath()));
         }

         // positron user data directory - needed for settings initialization
         std::string userDataDir = positron::options().userDataDir();
         if (!userDataDir.empty())
         {
            pProfile->config.args.push_back(
                     std::make_pair("--positron-user-data-dir", userDataDir));
         }
      }

      // which type of session storage to use
      pProfile->config.args.push_back(
         std::make_pair("--session-use-file-storage", options().sessionUseFileStorage() ? "1" : "0"));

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

      // Set up RPC environment variables for ActiveSession RPCs.
      core::system::setenv(&(pProfile->config.environment), kServerRpcSocketPathEnvVar, serverRpcSocketPath().getAbsolutePath());
      core::system::setenv(&(pProfile->config.environment), kServerLocalSocketPathEnvVar, serverLocalSocketPath().getAbsolutePath());

      // set environment variable indicating if legacy homepage should be the default
      if (getServerBoolOption(kServerUseLegacyHomepage))
      {
         core::system::setenv(&(pProfile->config.environment),
                              "RSTUDIO_USE_LEGACY_HOMEPAGE", "1");
      }
   }
   else
      LOG_DEBUG_MESSAGE("In sessionProfileFilter not for workspaces scope");

   // for both rworkspaces and rsession set an environment variable indicating
   // whether support for user home pages is enabled
   if (getServerBoolOption(kServerUserHomePage))
   {
      core::system::setenv(&(pProfile->config.environment),
                           kRStudioUserHomePage, "1");
   }
}

void handleWorkspaceRpcResponse(const http::Response& response)
{
}

void handleWorkspaceRpcError(const Error& error)
{
   LOG_DEBUG_MESSAGE("Error from workspaces rpc: " + error.asString());
}

void sendSessionStatusUpdate(const std::string& username, const std::string& sessionId,
                             const std::string& status, const std::string& statusMessage)
{

   server_core::sessions::SessionStatusUpdate updateMessage(username, sessionId, status, statusMessage);
   json::Array params;
   json::Object eventJson = updateMessage.toJson();
   params.push_back(eventJson);

   LOG_DEBUG_MESSAGE("Sending session status update to rworkspaces: " + eventJson.writeFormatted());

   // send the session status event to rworkspaces
   server::workspaces::sendMethodToWorkspaces(
            server::server()->ioContext(),
            username,
            kWorkspacesSessionStatusUpdateMethod,
            params,
            boost::bind(handleWorkspaceRpcResponse, _1),
            boost::bind(handleWorkspaceRpcError, _1));
}

void handleEventFromWorkspaces(const DistributedEvent& event)
{
   const json::Object& data = event.data();

   if (event.type() == DistEvtInitSession)
   {
      server_core::sessions::InitSession initSession;
      Error error = server_core::sessions::InitSession::fromJson(data, &initSession);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      auto onSessionEndpoints = [=](const rstudio::job_launcher::client::SessionEndpoints& endpoints,
                                    const rstudio::job_launcher::impls::JobPtr& pJob)
      {
         if (endpoints.size() != 0)
         {
            boost::posix_time::time_duration startDuration = boost::posix_time::microsec_clock::universal_time() - pJob->submissionTime;
            std::string sessionEditor = job_launcher::getEditorFromJob(pJob);
            LOG_DEBUG_MESSAGE("Started session: " + sessionEditor + "(" + initSession.sessionId + ") for " + initSession.username + " in: " +
                              std::to_string(startDuration.total_seconds()) + "." +
                              std::to_string(startDuration.total_milliseconds() % 1000) + "s");

            sendSessionStatusUpdate(initSession.username, initSession.sessionId, server_core::sessions::SessionStatusUpdate::Status::Running, "");

            metrics::sessionStart(sessionEditor, initSession.username, startDuration);
         }
         else
            sendSessionStatusUpdate(initSession.username, initSession.sessionId, server_core::sessions::SessionStatusUpdate::Status::Failed, "No endpoints for session found");
      };

      auto onSessionEndpointsError = [=](const Error& error)
      {
         Error newError = error;
         if (error.getCode() == rstudio::job_launcher::client::errc::ObjectNotFound)
         {
            newError.addProperty("description", "No jobs found for session");
            sendSessionStatusUpdate(initSession.username, initSession.sessionId, server_core::sessions::SessionStatusUpdate::Status::NoJobForSession, "No job found for session");
            LOG_DEBUG_MESSAGE("No jobs found for session for initSession event: " + initSession.sessionId);
         }
         else
         {
            newError.addProperty("description", "Error trying to get session endpoints for new session for workspaces");
            sendSessionStatusUpdate(initSession.username, initSession.sessionId, server_core::sessions::SessionStatusUpdate::Status::RequestError, "Error response retrieving endpoints");
            LOG_ERROR(error);
         }
      };

      using namespace session_proxy::overlay;
      error = getLauncherSessionEndpoints(initSession.sessionId,
                                          initSession.username,
                                          onSessionEndpoints,
                                          onSessionEndpointsError);
      if (error)
      {
         sendSessionStatusUpdate(initSession.username, initSession.sessionId, "failed", "Error in get endpoints request");
      }
   }
   else if (event.type() == DistEvtSessionExit)
   {
      // Do nothing
      // TODO - If this was the only location that handles this message, we can stop sending it
   }
   else
      LOG_DEBUG_MESSAGE("In handleEventFromWorkspaces - not the valid event type");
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


   if (!server::options().serverOffline())
      server::distributed_events::addServerDistributedEventHandler(handleEventFromWorkspaces);

   return Success();
}

void sendMethodToWorkspaces(
   boost::asio::io_context& ioContext,
   const std::string& username,
   const std::string& method,
   const core::json::Value& params,
   core::http::ResponseHandler responseHandler,
   core::http::ErrorHandler errorHandler,
   core::http::ChunkHandler chunkHandler,
   core::http::ConnectionRetryProfile retryProfile)
{
   using namespace rstudio::core;
   r_util::SessionContext context = session::workspaces::workspacesSessionContext(username);
   // determine path to user workspaces stream
   std::string streamFile = r_util::sessionContextFile(context);
   FilePath streamPath = server_core::sessions::local_streams::streamPath(streamFile);

   server_core::sessions::sendMethodToSession(streamPath, "/workspaces/rpc/", ioContext, method, params,
                       responseHandler, errorHandler, chunkHandler, std::string(), retryProfile);
}



} // namespace workspaces
} // namespace server
} // namespace rstudio

