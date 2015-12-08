/*
 * WorkspacesServer.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include "WorkspacesServer.hpp"

#include <core/Error.hpp>
#include <core/PeriodicCommand.hpp>
#include <core/FileLock.hpp>

#include <core/r_util/RActiveSessions.hpp>

#include <core/json/JsonRpc.hpp>

#include <session/SessionWorkspaces.hpp>
#include <session/SessionScopes.hpp>
#include <session/SessionConstants.hpp>
#include <session/projects/ProjectsSettings.hpp>

#include "WorkspacesOptions.hpp"
#include "WorkspacesHome.hpp"

#include "workspaces-config.h"

using namespace rstudio::core ;

namespace rstudio {
namespace session {
namespace workspaces {

namespace {


bool validateConnection(
      boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   if (options().limitRpcClientUid() != -1)
   {
      if (pConnection->request().remoteUid() != options().limitRpcClientUid())
      {
         http::Response& response = pConnection->response();
         response.setError(http::status::Unauthorized, "Unauthorized");
         pConnection->writeResponse();
         return false;
      }
   }

   return true;
}

namespace {

using namespace r_util;

boost::shared_ptr<ActiveSession> activeSession(
      const ProjectId& projectId,
      const std::string& id,
      const std::vector<boost::shared_ptr<ActiveSession> >& sessions)
{
   BOOST_FOREACH(boost::shared_ptr<ActiveSession> pSession, sessions)
   {
      ProjectId sessionProjectId = projectToProjectId(
                                         options().userScratchPath(),
                                         options().sharedStoragePath(),
                                         pSession->project());

      if (sessionProjectId == projectId && pSession->id() == id)
         return pSession;
   }

   return boost::shared_ptr<ActiveSession>();
}

boost::shared_ptr<ActiveSession> activeSessionForProjectId(
      const ProjectId& projectId,
      const std::vector<boost::shared_ptr<ActiveSession> >& sessions)
{
   BOOST_FOREACH(boost::shared_ptr<ActiveSession> pSession, sessions)
   {
      ProjectId sessionProjectId = projectToProjectId(
                                         options().userScratchPath(),
                                         options().sharedStoragePath(),
                                         pSession->project());
      if (sessionProjectId == projectId)
         return pSession;
   }

   return boost::shared_ptr<ActiveSession>();
}

boost::shared_ptr<ActiveSession> lastActiveSession(
      const std::vector<boost::shared_ptr<ActiveSession> >& sessions)
{
   boost::shared_ptr<ActiveSession> pSelectedSession;
   BOOST_FOREACH(boost::shared_ptr<ActiveSession> pSession, sessions)
   {
      // skip shared projects when project sharing is disabled (this allows us
      // to recover when our most recently opened project was a shared project)
      if (!options().allowProjectSharing() &&
          r_util::isSharedPath(pSession->project(), options().userHomePath()))
      {
         continue;
      }

      if (!pSelectedSession)
         pSelectedSession = pSession;
      else if (pSession->lastUsed() > pSelectedSession->lastUsed())
         pSelectedSession = pSession;
   }

   return pSelectedSession;
}

} // anonymous namespace


Error defaultSessionScopeUrl(const ProjectId& projectId,
                             const std::string& id,
                             std::string* pUrl)
{
   // determine scope
   using namespace r_util;
   using namespace session::projects;
   r_util::SessionScope scope;
   std::string urlSuffix;

   // get all the active sessions
   ActiveSessions activeSessions(options().userScratchPath());
   std::vector<boost::shared_ptr<ActiveSession> > sessions =
                               activeSessions.list(options().userHomePath());

   // determine whether we may be showing the server home page
   std::string showServerHomeSetting = kServerHomeNever;
   if (options().showUserHomePage())
      showServerHomeSetting = workspaces::getShowServerHome(options().userScratchPath());
   bool showServerHome =
      (showServerHomeSetting == kServerHomeAlways) ||
      (showServerHomeSetting == kServerHomeSessions && sessions.size() > 1);

   // see if this matches an active session exactly
   boost::shared_ptr<ActiveSession> pSession = activeSession(projectId,
                                                             id,
                                                             sessions);

   // no match yet
   if (!pSession)
   {
      // perhaps we can find an existing session with this project?
      pSession = activeSessionForProjectId(projectId, sessions);

      // no match yet
      if (!pSession)
      {
         // if the user isn't looking for a specific project and
         // we aren't showing the home page then we can try to get
         // the most recently active session
         if (projectId.id().empty() && !showServerHome)
            pSession = lastActiveSession(sessions);
      }
   }

   // if we have a session then create a scope for it and then validate it
   if (pSession)
   {
      // create the scope
      scope = r_util::SessionScope::fromProject(
                 pSession->project(),
                 pSession->id(),
                 session::filePathToProjectId(options().userScratchPath(),
                                              options().sharedStoragePath()));

      // validate that the session open is going to work (otherwise we
      // could get into an infinite redirect loop trying to open the
      // same project over and over again). this runs the exact same
      // code as sessions options does at startup to validate
      FilePath userHomePath = options().userHomePath();
      FilePath userScratchPath = options().userScratchPath();
      FilePath sharedStoragePath = options().sharedStoragePath();
      std::string projectPath;
      core::r_util::SessionScopeState scopeState =
            r_util::validateSessionScope(scope,
                                        userHomePath,
                                        userScratchPath,
                                        session::projectIdToFilePath(
                                           userScratchPath,
                                           sharedStoragePath),
                                        &projectPath);

      // validate that we aren't opening a shared project when sharing is
      // disabled
      if (!options().allowProjectSharing() &&
          r_util::isSharedPath(projectPath, userHomePath))
         scopeState = r_util::ScopeInvalidProject;

      if (scopeState != core::r_util::ScopeValid)
      {
         // invalid so reset scope to empty (so we hit the codepath below)
         scope = r_util::SessionScope();
      }
   }
   // couldn't find a session and we are showing the home page
   // so set the scope to workspaceSessionScope and path to
   // the workspaces home page
   else if (showServerHome)
   {
      scope = session::workspaces::workspacesSessionScope();
      urlSuffix = (kWorkspaces "/");
   }

   // if we don't have a scope yet then we need to allocate a new session
   if (scope.empty())
   {
      // resolve which project to open in the absence of any sessions
      ProjectsSettings projSettings(options().userScratchPath());
      std::string nextSessionProject = projSettings.nextSessionProject();
      FilePath lastProjectPath = projSettings.lastProjectPath();
      std::string project;

      // if the url has a project in it then try to use that
      if (!projectId.id().empty())
      {
         if (projectId.id() == kProjectNoneId)
         {
            project = kProjectNone;
         }
         else
         {
            FilePath userScratchPath = options().userScratchPath();
            FilePath sharedStoragePath = options().sharedStoragePath();
            project = session::projectIdToFilePath(
                     userScratchPath, sharedStoragePath)(projectId);
         }
      }

      // if we still don't have a project then use global hints
      if (project.empty())
      {
         std::string projectFile;

         // We use nextSessionProject to migrate from v0.99a (that ensures
         // that we use the same project it was using during it's last
         // suspend operation). If nextSessionProject doesn't exist then
         // we check lastProjectPath (which would be populated by the
         // last quit operation)
         if (!nextSessionProject.empty())
         {
            projSettings.setNextSessionProject(""); // one shot
            projectFile = nextSessionProject;
         }
         else if (!lastProjectPath.empty())
         {
            projSettings.setLastProjectPath(FilePath()); // one shot
            projectFile = FilePath::createAliasedPath(lastProjectPath,
                                                  options().userHomePath());
         }

         // if we have a project file then resolve it to a project dir
         if (!projectFile.empty())
         {
            // get an aliased version of the project parent
            FilePath projPath = FilePath::resolveAliasedPath(projectFile,
                                                             options().userHomePath());
            if (projPath.exists() && !projPath.isDirectory())
            {
               FilePath projDirPath = projPath.parent();
               project = FilePath::createAliasedPath(projDirPath,
                                                     options().userHomePath());
            }
         }
      }

      // if we have a project then validate and add a new session for it
      if (!project.empty() && (project != kProjectNone))
      {
         FilePath projPath = FilePath::resolveAliasedPath(project,
                                                          options().userHomePath());

         // verify that it exists and isn't a disallowed shared project
         if (projPath.exists() &&
             (options().allowProjectSharing() ||
              !r_util::isSharedPath(projPath.absolutePath(),
                                    options().userHomePath())))
         {
            // allocate a session
            std::string id;
            Error error = activeSessions.create(project,
                                                project,
                                                &id);
            if (error)
               return error;

            // create a scope from it
            scope = r_util::SessionScope::fromProject(
                  project,
                  id,
                  session::filePathToProjectId(options().userScratchPath(),
                                               options().sharedStoragePath()));
         }
      }
   }

   // if we still don't have a scope then use project none
   if (scope.empty())
   {
      // allocate a session
      std::string id;
      Error error = activeSessions.create(kProjectNone,
                                          "~",
                                          &id);
      if (error)
         return error;

      // create a scope from it
      scope = r_util::SessionScope::projectNone(id);
   }

   // return scope as url path
   *pUrl = r_util::urlPathForSessionScope(scope);
   *pUrl += urlSuffix;
   return Success();
}

void handleDefaultSessionScope(
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   // validate connection
   if (!validateConnection(ptrConnection))
      return;

   // get url parameters
   std::string project = ptrConnection->request().queryParamValue("project");
   std::string id = ptrConnection->request().queryParamValue("id");

   // get session scope url
   std::string url;
   Error error = defaultSessionScopeUrl(ProjectId(project), id, &url);
   if (!error)
   {
      ptrConnection->response().setContentType("text/plain");
      ptrConnection->response().setBody(url);
      ptrConnection->writeResponse();
   }
   else
   {
      LOG_ERROR(error);
      ptrConnection->writeError(error);
   }
}


void handleRpcRequest(
               boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   // validate connection
   if (!validateConnection(ptrConnection))
      return;

   // parse request
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(ptrConnection->request().body(),
                                           &request);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(ptrConnection->response()));
   }

   /* handle methods here
   else if (request.method == kFooMethod)
   {

   }
   */
   else
   {
      Error methodError = Error(json::errc::MethodNotFound, ERROR_LOCATION);
      methodError.addProperty("method", request.method);
      LOG_ERROR(methodError);
      json::setJsonRpcError(methodError, &(ptrConnection->response()));
   }

   // write response
   ptrConnection->writeResponse();
}

bool refreshLocks()
{
   FileLock::refresh();
   return true;
}

} // anonymous namespace

Server& server()
{
   static Server instance;
   return instance;
}

Server::Server()
   : httpServer_("RStudio Workspaces",
                 std::string(),
                 core::system::EveryoneReadWriteMode),
     terminationSignalSet_(httpServer_.ioService())
{
   // wait for termination signals
   addTerminationSignal(SIGINT);
   addTerminationSignal(SIGTERM);
   addTerminationSignal(SIGHUP);
   addTerminationSignal(SIGQUIT);
   addTerminationSignal(SIGUSR1);
   addTerminationSignal(SIGUSR2);
   terminationSignalSet_.async_wait(
        boost::bind(&Server::handleTerminationSignal, this,
                                    boost::asio::placeholders::error));

   // setup a response filter to record the time of the last request
   recordLastRequestTime();
   httpServer_.setResponseFilter(boost::bind(&Server::recordLastRequestTime,
                                             this));

   // scheduled command to check for timeout
   httpServer_.addScheduledCommand(boost::shared_ptr<ScheduledCommand>(
                  new PeriodicCommand(
#ifdef RSTUDIO_DEVELOPMENT
                      boost::posix_time::seconds(5),
#else
                      boost::posix_time::minutes(1),
#endif
                      boost::bind(&Server::checkForTimeout, this))));
   
   httpServer_.addScheduledCommand(boost::shared_ptr<ScheduledCommand>(
                  new PeriodicCommand(FileLock::getRefreshRate(),
                  refreshLocks)));
}

Error Server::init()
{
   Error error =  httpServer_.init(
                        workspacesLocalStreamPath(core::system::username()));
   if (error)
      return error;

   // register workspaces api entry points
   httpServer_.addHandler(kWorkspacesPath kWorkspacesRpc, handleRpcRequest);
   httpServer_.addHandler(kWorkspacesPath kWorkspacesDefaultSessionScope,
                          handleDefaultSessionScope);

   // register api and file handlers if home page is enabled
   if (options().showUserHomePage())
   {
      httpServer_.addBlockingHandler(kWorkspacesHomeApi,
                                     home::apiRequestHandler);

      httpServer_.addBlockingHandler(kWorkspacesPath,
           boost::bind(http::util::fileRequestHandler,
                          options().wwwPath().absolutePath(),
                          kWorkspacesHome,
                          _1, _2));
   }

   return Success();
}

Error Server::run()
{
   return httpServer_.runSingleThreaded();
}

void Server::addTerminationSignal(int sig)
{
   boost::system::error_code ec;
   terminationSignalSet_.add(sig, ec);
   if (ec)
   {
      Error error(ec, ERROR_LOCATION);
      error.addProperty("signal", sig);
      LOG_ERROR(error);
   }
}

void Server::handleTerminationSignal(const boost::system::error_code& ec)
{
   if (!ec)
   {
      httpServer_.stop();
   }
   else
   {
      LOG_ERROR(Error(ec, ERROR_LOCATION));
   }
}

bool Server::checkForTimeout()
{
   if ((lastRequestTime_ + options().timeout()) < now())
   {
      httpServer_.stop();
      return false;
   }
   else
   {
      return true;
   }
}

void Server::recordLastRequestTime()
{
   lastRequestTime_ = now();
}

boost::posix_time::ptime Server::now()
{
   return boost::posix_time::microsec_clock::universal_time();
}


} // namespace workspaces
} // namespace session
} // namespace rstudio
