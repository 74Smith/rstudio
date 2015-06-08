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

#include <core/r_util/RActiveSessions.hpp>

#include <core/json/JsonRpc.hpp>

#include <session/SessionWorkspaces.hpp>
#include <session/SessionScopes.hpp>
#include <session/projects/ProjectsSettings.hpp>

#include "WorkspacesOptions.hpp"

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

Error defaultSessionScopeUrl(const std::string& projectId, std::string* pUrl)
{
   // determine scope
   using namespace r_util;
   using namespace session::projects;
   r_util::SessionScope scope;

   ActiveSessions activeSessions(options().userScratchPath());
   std::vector<boost::shared_ptr<ActiveSession> > sessions =
                                                   activeSessions.list();
   if (!sessions.empty())
   {
      // look for an existing session that has this project
      boost::shared_ptr<ActiveSession> pSelectedSession;
      BOOST_FOREACH(boost::shared_ptr<ActiveSession> pSession, sessions)
      {
         // matching project id automatically wins
         std::string sessionProjectId = projectToProjectId(
                                            options().userScratchPath(),
                                            pSession->project());
         if (sessionProjectId == projectId)
         {
            pSelectedSession = pSession;
            break;
         }
         
         // otherwise, the most recently active wins
         if (!pSelectedSession)
            pSelectedSession = pSession;
         else if (pSession->lastUsed() > pSelectedSession->lastUsed())
            pSelectedSession = pSession;
      }
      
      // create the scope
      scope = r_util::SessionScope::fromProject(
                 pSelectedSession->project(),
                 pSelectedSession->id(),
                 session::filePathToProjectId(options().userScratchPath()));

      // validate that the session open is going to work (otherwise we
      // could get into an infinite redirect loop trying to open the
      // same project over and over again). this runs the exact same
      // code as sessions options does at startup to validate
      if (scope.isProjectNone())
      {
         if (!r_util::validateSessionScopeId(options().userScratchPath(),
                                             scope.id()))
         {
            // invalid so reset scope to empty (will resolve to a new
            // project none session below)
            scope = r_util::SessionScope();
         }
      }
      else
      {
         FilePath userHomePath = options().userHomePath();
         FilePath userScratchPath = options().userScratchPath();
         std::string projectPath;
         if (!r_util::validateProjectSessionScope(
                              scope,
                              userHomePath,
                              userScratchPath,
                              session::projectIdToFilePath(userScratchPath),
                              &projectPath))
         {
            // invalid so reset scope to empty (will resolve to a new
            // project none session below)
            scope = r_util::SessionScope();
         }
      }
   }
   else
   {
      // resolve which project to open in the absence of any sessions
      ProjectsSettings projSettings(options().userScratchPath());
      std::string nextSessionProject = projSettings.nextSessionProject();
      FilePath lastProjectPath = projSettings.lastProjectPath();
      std::string project;

      // We use nextSessionProject to migrate from v0.99a (that ensures
      // that we use the same project it was using during it's last
      // suspend operation). If nextSessionProject doesn't exist then
      // we check lastProjectPath (which would be populated by the
      // last quit operation)
      if (!nextSessionProject.empty())
      {
         projSettings.setNextSessionProject(""); // one shot
         project = nextSessionProject;
      }
      else if (!lastProjectPath.empty())
      {
         projSettings.setLastProjectPath(FilePath()); // one shot
         project = FilePath::createAliasedPath(lastProjectPath,
                                               options().userHomePath());
      }

      if (!project.empty() && (project != kProjectNone))
      {
         // verify that it exists
         FilePath projPath = FilePath::resolveAliasedPath(project,
                                                          options().userHomePath());
         if (projPath.exists() && !projPath.isDirectory())
         {
            // get an aliased version of the project parent
            FilePath projDirPath = projPath.parent();
            project = FilePath::createAliasedPath(projDirPath,
                                                  options().userHomePath());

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
                  session::filePathToProjectId(options().userScratchPath()));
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
   return Success();
}

void handleDefaultSessionScope(
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   // validate connection
   if (!validateConnection(ptrConnection))
      return;

   // get url parameters (id currently not used)
   std::string project = ptrConnection->request().queryParamValue("project");
   // std::string id = ptrConnection->request().queryParamValue("id");

   // get session scope url
   std::string url;
   Error error = defaultSessionScopeUrl(project, &url);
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
                  new PeriodicCommand(boost::posix_time::minutes(1),
                  boost::bind(&Server::checkForTimeout, this))));
}

Error Server::init()
{
   Error error =  httpServer_.init(
                        workspacesLocalStreamPath(core::system::username()));
   if (error)
      return error;

   httpServer_.addHandler(kWorkspacesPath kWorkspacesRpc, handleRpcRequest);
   httpServer_.addHandler(kWorkspacesPath kWorkspacesDefaultSessionScope,
                          handleDefaultSessionScope);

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
