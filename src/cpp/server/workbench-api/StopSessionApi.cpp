/*
 * StopSessionApi.cpp
 *
 * Copyright (C) 2024 by Posit, PBC
 *
 * Unless you have received this program directly from Posit pursuant
 * to the terms of a commercial license agreement with Posit, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "WorkbenchApi.hpp"

#include <core/r_util/RSessionContext.hpp>

#include <server/ServerOptions.hpp>

#include <server/auth/api/AuthToken.hpp>
#include <server/auth/api/AuthTokenStore.hpp>
#include <server/session/ServerSessionProxyOverlay.hpp>

#include <session/SessionWorkspaces.hpp>

//#include "../ServerJobLauncher.hpp"
//##include "../ServerJobLauncherRpc.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace api {

namespace {

void handleStopSessionSuccessResponse(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                                      const http::Response& response)
{
   if (response.statusCode() == http::status::Ok)
   {
      LOG_DEBUG_MESSAGE("Success response from stop session: " + pConnection->request().debugInfoFinal());
      pConnection->response().setStatusCode(http::status::Ok);
      pConnection->writeResponse();
   }
   else
   {
      LOG_ERROR_MESSAGE("Error response from stop session: " + std::to_string(response.statusCode()) +
                        ": " + pConnection->request().debugInfoFinal());
      pConnection->response().setStatusCode(response.statusCode());
      pConnection->writeResponse();
   }
}

} // anon namespace 


void handleStopSessionRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }
   if (pConnection->request().method() != "POST" || request.method != kMethodStopSession)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid request method: " + pConnection->request().method() +
                  " " + request.method, ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   json::Object params = request.kwparams;
   std::string sessionIds;
   bool forceQuit, suspend;
   std::string requestUser;

   // If not set, will use the api token's user
   error = getJsonString(params, "session_ids", false /* optional */, &sessionIds);
   if (!error)
      error = json::getOptionalParam(params, "force_quit", false, &forceQuit);
   if (!error)
      error = json::getOptionalParam(params, "suspend", false, &suspend);
   if (!error)
      error = getJsonString(params, "user", true /* optional */, &requestUser);

   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   std::string authUser;
   // requires a user api token for the request user or admin privs to stop any session
   if (!api::validateRequest(pConnection, requestUser, Permission::WRITE, AccessLevel::USER,
                             false /* impersonate */, true /* allow cookie */, true /* require user */, &authUser))
   {
      pConnection->response().setStatusCode(http::status::Unauthorized);
      pConnection->writeResponse();
      return;
   }

   if (options().sessionUseFileStorage())
   {
      std::string command = forceQuit ? "kill" : (suspend ? "suspend" : "shutdown");
      std::string sessionUrl = "/workspaces/" + command + "_sessions?sessionIds=" + sessionIds;

      LOG_DEBUG_MESSAGE("Sending api request to rworkspaces: " + sessionUrl + " for: " + pConnection->request().debugInfo());

      sendGetRequestToWorkspaces(pConnection, sessionUrl, authUser,
                                 boost::bind(handleStopSessionSuccessResponse, pConnection, _1),
                                 boost::bind(writeErrorResponse, pConnection, _1));
   }
   else
   {
      std::vector<std::string> sessionsToStop;
      boost::split(sessionsToStop, sessionIds, boost::is_any_of(","));

      if (forceQuit || !suspend)
      {
         LOG_DEBUG_MESSAGE("Handling api request to stop sessions: " + sessionIds + " for: " + pConnection->request().debugInfo());
         session_proxy::overlay::sendStopSessions(pConnection->request(), authUser, sessionsToStop, forceQuit, true /* use abort from the api */);
      }
      else
      {
         LOG_DEBUG_MESSAGE("Handling api request to suspend sessions: " + sessionIds + " for: " + pConnection->request().debugInfo());
         session_proxy::overlay::sendSuspendSessions(pConnection->request(), authUser, sessionsToStop);
      }

      pConnection->response().setStatusCode(http::status::Ok);
      pConnection->writeResponse();
   }
}

} // namespace api
} // namespace server
} // namespace rstudio
