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

std::string defaultSessionScopeUrl()
{
   // get last project opened (none is used as the fallback)
   using namespace session::projects;
   r_util::SessionScope scope = r_util::SessionScope::projectNone();
   ProjectsSettings projSettings(options().userScratchPath());
   std::string lastOpened = projSettings.lastProjectOpened();
   if (!lastOpened.empty() && (lastOpened != kProjectNone))
   {
      // verify that it exists
      FilePath projPath = FilePath::resolveAliasedPath(lastOpened,
                                                       options().userHomePath());
      if (projPath.exists() && !projPath.isDirectory())
      {
         std::string proj = FilePath::createAliasedPath(projPath.parent(),
                                                        options().userHomePath());

         // create a scope from it
         scope = r_util::SessionScope::fromProjectPath(
                    proj,
                    kDefaultSessionScopeId,
                    session::filePathToProjectId(options().userScratchPath()));
      }
   }

   // return scope as url path
   return r_util::urlPathForSessionScope(scope);
}

void handleDefaultSessionScope(
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   // validate connection
   if (!validateConnection(ptrConnection))
      return;

   ptrConnection->response().setContentType("text/plain");
   ptrConnection->response().setBody(defaultSessionScopeUrl());
   ptrConnection->writeResponse();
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
