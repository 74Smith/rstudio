/*
 * ResumeSessionApi.cpp
 *
 * Copyright (C) 2024 by RStudio, PBC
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

#include "WorkbenchApi.hpp"

#include <server/auth/api/AuthToken.hpp>
#include <server/auth/api/AuthTokenStore.hpp>
#include <server/ServerOptions.hpp>
#include <server/session/ServerSessionProxyOverlay.hpp>

#include <session/SessionWorkspaces.hpp>
#include <core/r_util/RSessionContext.hpp>

#include "../ServerJobLauncher.hpp"
#include "../ServerJobLauncherRpc.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace api {

namespace {

void launchSessionResponseHandler(const json::Object& proxyResult, 
                                  const std::string& username,
                                  boost::shared_ptr<core::http::AsyncConnection> pConnection, 
                                  bool launched,
                                  const Error& error)
{
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
   }
   else
   {
      LOG_DEBUG_MESSAGE("Response for /api/launch_session: " + proxyResult.writeFormatted() + ": " + pConnection->request().debugInfoFinal());
      json::setJsonRpcResult(proxyResult, &(pConnection->response()));
      pConnection->writeResponse();
   }
}

void startResumeSession(boost::shared_ptr<core::http::AsyncConnection> ptrConnection, const std::string& username,
                        const std::string& sessionUrl, bool hasLaunchParams, const json::Value& launchParams,
                        const json::Object& proxyResult, const json::Array& startHooks,
                        const json::Array& stopHooks, const json::Array& environment)
{
   // For non-job launcher sessions, the session is started by connecting to the URL implicitly so we are done
   if (!job_launcher::launcherSessionsEnabled(false))
   {
      // propagating the response from rworkspaces
      ptrConnection->response().setBody(proxyResult.write());
      ptrConnection->writeResponse();
   }
   else
   {
      // send /job_launcher_rpc/launch_session - JsonRpcRequest method launch_session, pass through launch_parameters
      // username
      json::JsonRpcRequest jsonRequest;
      jsonRequest.method = "launch_session";
      jsonRequest.kwparams["session_url"] = sessionUrl;
      jsonRequest.kwparams["username"] = username;
      if (hasLaunchParams)
         jsonRequest.kwparams["launch_parameters"] = launchParams;

      // Like in launch_session, avoid creating the SessionScope using the fromX apis that only work in rsession/rworkspaces due to
      // the ProjectId needing a reference to the current user for the process.
      core::r_util::SessionScope scope;
      core::r_util::parseSessionUrl(sessionUrl, &scope, nullptr, nullptr);
      if (scope.empty())
      {
         Error error = Error(boost::system::errc::invalid_argument, "session url from rworkspaces failed to parse", ERROR_LOCATION);
         LOG_ERROR(error);
         writeErrorResponse(ptrConnection, error);
      }
      core::r_util::SessionContext context(username, scope);

      LOG_DEBUG_MESSAGE("Sending resume session to job launcher with params: " + jsonRequest.kwparams.writeFormatted() + " for: " + ptrConnection->request().debugInfo());

      job_launcher::rpc::sendLaunchSession(username, ptrConnection, context, jsonRequest,
                                           boost::bind(launchSessionResponseHandler, proxyResult, _1, _2, _3, _4),
                                           startHooks, stopHooks, environment);
   }
}

void handleUpdateSessionLaunchParamsResponse(boost::shared_ptr<core::http::AsyncConnection> ptrConnection, 
                                             const std::string& sessionId,
                                             const json::Value& launchParams,
                                             bool hasLaunchParams,
                                             const std::string& username,
                                             const json::Array& startHooks,
                                             const json::Array& stopHooks,
                                             const json::Array& environment,
                                             const http::Response& response)
{
   if (response.statusCode() != http::status::Ok)
   {
      LOG_ERROR_MESSAGE("Received invalid response to update_session_launch_params from rworkspaces: " +
                        std::to_string(response.statusCode()) + " for: " + ptrConnection->request().debugInfoFinal());
      ptrConnection->response().setError(response.statusCode(), "Proxied error from rworkspaces: " + response.statusMessage());
      ptrConnection->writeResponse();
      return;
   }
   json::Value proxyVal;
   Error error = proxyVal.parse(response.body());
   if (error)
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }

   if (!proxyVal.isObject())
   {
      LOG_ERROR_MESSAGE("Invalid return from rworkspaces for update_session_launch_params: " + response.body());
      Error error = Error(boost::system::errc::invalid_argument, "workspaces response not an object", ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }

   json::Object proxyResult = proxyVal.getObject();

   // The protocol:://host of the external request accessing the api
   std::string rootPrefix = ptrConnection->request().baseUri(core::http::BaseUriUse::External);

   std::string sessionUrl, projectId;
   error = json::readObject(proxyResult, 
                             "url", sessionUrl,
                             "project_id", projectId);
   if (error)
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }

   // since we send use_prefix: false to rworkspaces, need to add the prefix here and update the result object
   sessionUrl = rootPrefix + sessionUrl;
   proxyResult["url"] = sessionUrl;

   startResumeSession(ptrConnection, username, sessionUrl, hasLaunchParams, launchParams, proxyResult,
                      startHooks, stopHooks, environment);
}

} // anon namespace 


void handleResumeSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(ptrConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }
   if (ptrConnection->request().method() != "POST" || request.method != kMethodResumeSession)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid request method: " + ptrConnection->request().method() +
                  " " + request.method, ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }

   json::Object params = request.kwparams;
   std::string requestUser;
   bool hasLaunchParams;
   json::Value launchParams;
   std::string sessionId;
   json::Array startHooks;
   json::Array stopHooks;
   json::Array environment;

   // If not set, will use the api token's user
   error = getJsonString(params, "username", true /* optional */, &requestUser);
   if (!error)
      error = getJsonString(params, "session_id", false /* optional */, &sessionId);

   if (!error)
   {
      hasLaunchParams = params.hasMember("launch_parameters");
      if (hasLaunchParams)
      {
         launchParams = params["launch_parameters"];
         if (!launchParams.isObject() && !launchParams.isNull())
            error = core::Error(boost::system::errc::invalid_argument, "Expected object or null for launch_parameters", ERROR_LOCATION);
      }

      if (params.hasMember("start_hooks"))
      {
         json::Value vStartHooks = params["start_hooks"];
          if (!vStartHooks.isArray())
            error = core::Error(boost::system::errc::invalid_argument, "Expected array for start_hooks", ERROR_LOCATION);
         startHooks = vStartHooks.getArray();
      }

      if (params.hasMember("stop_hooks"))
      {
         json::Value vStopHooks = params["stop_hooks"];
          if (!vStopHooks.isArray())
            error = core::Error(boost::system::errc::invalid_argument, "Expected array for stop_hooks", ERROR_LOCATION);
         stopHooks = vStopHooks.getArray();
      }

      if (params.hasMember("environment"))
      {
         json::Value vEnvironemnt = params["environment"];
          if (!vEnvironemnt.isArray())
            error = core::Error(boost::system::errc::invalid_argument, "Expected array for environment", ERROR_LOCATION);
         environment = vEnvironemnt.getArray();
      }
   }

   if (error)
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }

   std::string authUser;
   // When the request user does not match the token.user, this request requires super-admin privs
   // (i.e. impersonate = true)
   // Note however that stopping a session only requires admin (write, impersonate = false)
   if (!api::validateRequest(ptrConnection, requestUser, Permission::WRITE, AccessLevel::USER,
                             true /* impersonate */, false /* allow cookie */, true /* require user */, &authUser))
   {
      ptrConnection->response().setStatusCode(http::status::Unauthorized);
      ptrConnection->writeResponse();
      return;
   }

   json::Object forwardParams;
   if (hasLaunchParams)
      forwardParams["launch_parameters"] = launchParams;
   forwardParams["session_id"] = sessionId;

   if (options().sessionUseFileStorage())
   {
      LOG_DEBUG_MESSAGE("Sending update_session_launch_params to rworkspaces: " + authUser + ": " + forwardParams.writeFormatted());

      sendJsonPostRequestToWorkspaces(ptrConnection, kWorkspacesHomeUpdateLaunchParams, authUser, forwardParams,
                                      boost::bind(handleUpdateSessionLaunchParamsResponse, ptrConnection, sessionId,
                                                  launchParams, hasLaunchParams, authUser, startHooks, stopHooks, environment, _1),
                                      boost::bind(writeErrorResponse, ptrConnection, _1));
   }
   else
   {
      std::string projectId, sessionUrl;

      std::string hostPageUrl = ptrConnection->request().headerValue("referer");

      // Calling getObject erases the value so need to copy this up front
      json::Value launchParamsVal = launchParams;

      json::Object launchParamsObj;
      if (hasLaunchParams)
         launchParamsObj = launchParams.getObject();

      Error error = session_proxy::overlay::beginSessionResume(authUser, sessionId, hostPageUrl, launchParamsObj, &projectId, &sessionUrl);
      if (error)
      {
         ptrConnection->response().setError(error);
         ptrConnection->writeResponse();
         return;
      }

      startResumeSession(ptrConnection, authUser, sessionUrl, hasLaunchParams, launchParamsVal, forwardParams,
                         startHooks, stopHooks, environment);
   }
}

} // namespace api
} // namespace server
} // namespace rstudio
