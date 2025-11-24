/*
 * SessionMainOverlay.cpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <shared_core/Error.hpp>
#include <core/DateTime.hpp>
#include <shared_core/FilePath.hpp>
#include <core/system/PosixSystem.hpp>
#include <shared_core/SafeConvert.hpp>

#include <session/http/SessionProxy.hpp>
#include <session/projects/SessionProjects.hpp>
#include <session/SessionConstants.hpp>
#include <session/SessionScopes.hpp>
#include <session/SessionOptions.hpp>
#include <session/SessionInvalidScope.hpp>
#include <session/SessionRouteLock.hpp>
#include <session/SessionModuleContext.hpp>
#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionWorkspaces.hpp>

#include "modules/overlay/AdminNotification.hpp"

#define kServerTmpDirEnvVar "RS_SERVER_TMP_DIR"

using namespace rstudio::core;

namespace rstudio {
namespace session {

namespace server_rpc::overlay
{
   core::Error initialize();
}

namespace overlay {

namespace {

static boost::shared_ptr<r_util::GlobalActiveSession> pGlobalSession;

void createGlobalActiveSession()
{
   if (!pGlobalSession)
   {
      // ensure the active session exists before attempting to create the global session
      r_util::ActiveSession& activeSession = module_context::activeSession();

      // existing global session does not exist, so create it
      std::string id = options().sessionScope().id();
      if (id.empty())
         id = activeSession.id();

      std::string rootDir = options().getOverlayOption(kSessionSharedStoragePath);
      if (rootDir.empty())
         rootDir = core::system::getenv(kServerTmpDirEnvVar);

      FilePath activeSessionsDir = FilePath(rootDir).completeChildPath("sessions").completeChildPath(system::username());
      if (!activeSessionsDir.exists())
      {
         // best effort attempt to create the directory if it does not exist
         Error error = activeSessionsDir.ensureDirectory();
         if (error)
            LOG_ERROR(error);

         // best effort attempt to change the permissions of the directory
         error = activeSessionsDir.changeFileMode(FileMode::USER_READ_WRITE_EXECUTE);
         if (error)
            LOG_ERROR(error);
      }

      FilePath sessionPath = activeSessionsDir.completeChildPath(id);
      Error error = sessionPath.ensureFile();
      if (error)
         LOG_ERROR(error);

      int timeoutKillHours = safe_convert::stringTo<int>(options().getOverlayOption(kTimeoutSessionKillOption), 0);
      pGlobalSession.reset(new r_util::GlobalActiveSession(sessionPath));

      pGlobalSession->setSessionId(id);
      pGlobalSession->setUsername(system::username());
      pGlobalSession->setUserHomeDir(system::userHomePath().getAbsolutePath());
      pGlobalSession->setSessionTimeoutKillHours(timeoutKillHours);
   }
}

r_util::GlobalActiveSessions& getGlobalActiveSessions()
{
   static boost::shared_ptr<r_util::GlobalActiveSessions> pActiveSessions;
   if (!pActiveSessions)
   {
      std::string rootDir = options().getOverlayOption(kSessionSharedStoragePath);
      if (rootDir.empty())
         rootDir = core::system::getenv(kServerTmpDirEnvVar);

      FilePath activeSessionsDir = FilePath(rootDir).completeChildPath("sessions").completeChildPath(system::username());
      pActiveSessions.reset(new r_util::GlobalActiveSessions(activeSessionsDir));
   }
   return *pActiveSessions;
}

r_util::GlobalActiveSession& getGlobalActiveSession()
{
   if (!pGlobalSession)
   {
      // try to get the global session from the existing ones
      std::string id = options().sessionScope().id();
      if (!id.empty())
         pGlobalSession = getGlobalActiveSessions().get(id);

      // if it still wasn't found (does not exist) create it
      if (!pGlobalSession)
      {
         createGlobalActiveSession();
      }
   }
   return *pGlobalSession;
}

void onInit(bool newSession)
{
   // start listening for admin notifications
   // this is done after the session initializes
   // so that we make sure that any ready notifications
   // are only delivered once the session is ready
   session::adminNotificationHandler().start();
}

void onClientInit()
{
   // parse the current state of admin notifications (and deliver any new ones)
   // we have to do this here on client init to ensure that the browser receives the notification
   // otherwise, if no client was connected, notifications that were delivered to a running session
   // (but with no client connected) would be missed
   session::adminNotificationHandler().handleNewAdminNotifications();
}

void onSessionInfo(json::Object*)
{
   // When the session info is updated, check to see if the user has opened a project. This
   // fires every time someone attaches to the session, so if a project is closed while a
   // session is active/suspended and then the user attaches to the session again, the project
   // will be reopened. If we would prefer to leave the project closed in this edge case, we
   // can move this to a different place in the control flow.
   r_util::ProjectId projectId = session::options().sessionScope().project();
   if (projectId.id().empty())
   {
      return;
   }
   FilePath userScratchPath = session::options().userScratchPath();
   FilePath closedPath = session::workspaces::projectClosedPath(userScratchPath, projectId);
   // If the project has been closed, reopen it by removing the marker file.
   Error error = closedPath.removeIfExists();
   if (error)
   {
      // If the close file couldn't be deleted, log the error, but there's not much
      // we can do about it. It won't prevent the user from loading the project.
      LOG_ERROR(error);
   }
}

void onShutdown(boost::function<core::Error()> removeRouteFunction)
{
   Error error = removeRouteFunction();
   if (error)
      LOG_ERROR(error);

   // stop listening for admin notifications
   session::adminNotificationHandler().stop();
}

void onDestroyed()
{
   r_util::GlobalActiveSession& globalActiveSession = getGlobalActiveSession();

   Error error = globalActiveSession.destroy();
   if (error)
      LOG_ERROR(error);
}

} // anonymous namespace

Error initialize()
{
   // check for invalid session scope. if we have one then write a sentinel
   // file and exit with an error
   if (options().scopeState() != r_util::ScopeValid)
   {
      if (options().getBoolOverlayOption(kLauncherSessionOption))
      {
         // inform the server routing that we are exiting due to
         // invalid session scope via immediate process exit
         std::cerr << "Invalid session scope "
                   << safe_convert::numberToString(options().scopeState())
                   << " - is the user's home drive properly mounted and writeable by both "
                   << "RStudio Server and the session?"
                   << std::endl;
         ::_exit(SESSION_EXIT_CODE_OFFSET + options().scopeState());
      }
      else
      {
         // write file
         session::writeInvalidScope(options().sessionContext(),
                                    options().scopeState());
      }

      // exit with error (set expected=true to prevent logging)
      Error error = core::pathNotFoundError(ERROR_LOCATION);
      error.setExpected();
      return error;
   }

   // create a system entry for this session
   createGlobalActiveSession();

   // connect to init event
   module_context::events().afterSessionInitHook.connect(onInit);

   // connect to client init
   module_context::events().onClientInit.connect(onClientInit);

   // connect to session info event
   module_context::events().onSessionInfo.connect(onSessionInfo);

   // connect to destroyed event
   module_context::events().onDestroyed.connect(onDestroyed);

   // don't proceed if there is no session route
   if (sessionRoute().empty())
      return Success();

   // acquire session lock
   session::SessionRouteLock routeLock(options().userScratchPath(),
                                       options().sessionScope());

   // acquire the session lock
   Error error = routeLock.acquire();
   if (error)
      return error;

   // verify route (and signup for exit event to remove the route file)
   error = routeLock.verifyRoute();
   if (!error)
      module_context::events().onShutdown.connect(
             boost::bind(onShutdown, routeLock.removeRouteFunction()));

   return error;
}

Error initializeSessionProxy()
{
   Error error = rstudio::session::server_rpc::overlay::initialize();
   if (error)
      return error;
   return session_proxy::initialize();
}

} // namespace overlay
} // namespace session
} // namespace rstudio
