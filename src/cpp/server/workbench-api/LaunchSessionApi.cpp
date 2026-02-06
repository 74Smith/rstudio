/*
 * LaunchSessionApi.cpp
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

#include <server/auth/api/AuthToken.hpp>
#include <server/auth/api/AuthTokenStore.hpp>
#include <server/ServerOptions.hpp>
#include <server/session/ServerSessionProxyOverlay.hpp>

#include <session/SessionWorkspaces.hpp>
#include <core/http/URL.hpp>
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
      LOG_DEBUG_MESSAGE("Response for /api/launch_session: " + proxyResult.writeFormatted() + ": " + pConnection->request().debugInfoResponse(pConnection->response()));
      json::setJsonRpcResult(proxyResult, &(pConnection->response()));
      pConnection->writeResponse();
   }
}

void sendApiLaunchSession(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                          const std::string& username,
                          const std::string& sessionId,
                          const std::string& projectId,
                          const std::string& sessionUrl,
                          const json::Value& launchParams,
                          bool hasLaunchParams,
                          const json::Array& startHooks,
                          const json::Array& stopHooks,
                          const json::Array& environment,
                          const std::string& openFile,
                          const json::Object& proxyResult)
{
   // send /job_launcher_rpc/launch_session - JsonRpcRequest method launch_session, pass through launch_parameters
   // username
   json::JsonRpcRequest jsonRequest;
   jsonRequest.method = "launch_session";
   jsonRequest.kwparams["session_url"] = sessionUrl;
   jsonRequest.kwparams["id"] = sessionId;
   jsonRequest.kwparams["project_id"] = projectId;
   jsonRequest.kwparams["username"] = username;
   if (hasLaunchParams)
      jsonRequest.kwparams["launch_parameters"] = launchParams;

   // Note: The SessionScope apis like fromProjectId don't work in rserver. They use the system's current user to create the ProjectId.
   // That's why we parse this info from the sessionUrl instead of using SessionScope::fromProjectId.
   core::r_util::SessionScope scope;
   core::r_util::parseSessionUrl(sessionUrl, &scope, nullptr, nullptr);
   if (scope.empty())
   {
      Error error = Error(boost::system::errc::invalid_argument, "session url from rworkspaces failed to parse", ERROR_LOCATION);
      error.addProperty("url", sessionUrl);
      LOG_ERROR(error);
      writeErrorResponse(pConnection, error);
   }
   core::r_util::SessionContext context(username, scope);

   LOG_DEBUG_MESSAGE("Sending launch session to job launcher with params: " + jsonRequest.kwparams.writeFormatted() + " for: " + pConnection->request().debugInfo());

   job_launcher::rpc::sendLaunchSession(username, pConnection, context, jsonRequest, boost::bind(launchSessionResponseHandler,
                                        proxyResult, _1, _2, _3, _4), startHooks, stopHooks, environment, openFile);
}

std::string getRootPrefix(const core::http::Request& request)
{
   // The protocol:://host of the external request accessing the api
   core::http::URL url(request.proxiedUri());
   std::string rootPrefix = url.protocol() + "://" + url.hostname();
   if (url.port() != 80 && url.port() != 443)
      rootPrefix += ":" + std::to_string(url.port());

   return rootPrefix;
}

void handleNewSessionUrlResponse(boost::shared_ptr<core::http::AsyncConnection> ptrConnection, 
                                 const json::Value& launchParams,
                                 bool hasLaunchParams,
                                 const std::string& username,
                                 const json::Array& startHooks,
                                 const json::Array& stopHooks,
                                 const json::Array& environment,
                                 const std::string& openFile,
                                 const http::Response& response)
{
   if( response.statusCode() < 200 || response.statusCode() > 299)
   {
      // Unfortunately, on a 500 series status code, the response from rworkspaces embeds the error message in the body, and does not include it in a separate header 
      Error error = Error(boost::system::errc::io_error, 
                          "rworkspaces response for new_session_url did not indicate success. Status Code:" + safe_convert::numberToString(response.statusCode()) +
                          " Body: " + response.body(),
                          ERROR_LOCATION);

      writeErrorResponse(ptrConnection, error);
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
      LOG_ERROR_MESSAGE("Invalid return from rworkspaces for new_session_url: " + response.body());
      Error error = Error(boost::system::errc::invalid_argument, "workspaces response not an object", ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }

   json::Object proxyResult = proxyVal.getObject();

   std::string rootPrefix = getRootPrefix(ptrConnection->request());

   std::string sessionUrl, sessionId, projectId;
   error = json::readObject(proxyResult, 
                             "url", sessionUrl,
                             "id", sessionId,
                             "project_id", projectId);
   if (error)
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }

   // since we send use_prefix: false to rworkspaces, need to add the prefix here and update the result object
   sessionUrl = rootPrefix + sessionUrl;
   proxyResult["url"] = sessionUrl;

   // For non-job launcher sessions, the session is started by connecting to the URL implicitly so we are done
   if (!job_launcher::launcherSessionsEnabled(false))
   {
      // propagating the response from rworkspaces
      ptrConnection->response().setBody(proxyResult.write());
      ptrConnection->writeResponse();
   }
   else
   {
      sendApiLaunchSession(ptrConnection, username, sessionId, projectId, sessionUrl, launchParams,
                           hasLaunchParams, startHooks, stopHooks, environment, openFile, proxyResult);
   }
}

} // anon namespace 


void handleLaunchSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(ptrConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }
   if (ptrConnection->request().method() != "POST" || request.method != kMethodLaunchSession)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid request method: " + ptrConnection->request().method() +
                  " " + request.method, ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }

   json::Object params = request.kwparams;
   std::string requestUser;
   std::string sessionName;
   std::string editorName;
   bool hasLaunchParams;
   json::Value launchParamsVal;
   json::Object launchParams;
   std::string projectId;
   std::string workingDir;
   std::string openFile;
   json::Array startHooks;
   json::Array stopHooks;
   json::Array environment;

   // If not set, will use the api token's user
   error = getJsonString(params, "username", true /* optional */, &requestUser);
   if (!error)
      error = getJsonString(params, "name", true /* optional */, &sessionName);
   if (!error)
      error = getJsonString(params, "working_directory", true /* optional */, &workingDir);
   if (!error)
      error = getJsonString(params, "workbench", false /* optional */, &editorName);
   if (!error)
      error = getJsonString(params, "project_id", true /* optional */, &projectId);
   if (!error)
      error = getJsonString(params, "open_file", true /* optional */, &openFile);

   if (!error)
   {
      hasLaunchParams = params.hasMember("launch_parameters");
      if (hasLaunchParams)
      {
         launchParamsVal = params["launch_parameters"];
         if (!launchParamsVal.isObject() && !launchParamsVal.isNull())
            error = core::Error(boost::system::errc::invalid_argument, "Expected object or null for launch_parameters", ERROR_LOCATION);
      }

      if (params.hasMember("start_hooks")) {
         json::Value vStartHooks = params["start_hooks"];
          if (!vStartHooks.isArray())
            error = core::Error(boost::system::errc::invalid_argument, "Expected array for start_hooks", ERROR_LOCATION);
         startHooks = vStartHooks.getArray();
      }

      if (params.hasMember("stop_hooks")) {
         json::Value vStopHooks = params["stop_hooks"];
          if (!vStopHooks.isArray())
            error = core::Error(boost::system::errc::invalid_argument, "Expected array for stop_hooks", ERROR_LOCATION);
         stopHooks = vStopHooks.getArray();
      }

      if (params.hasMember("environment")) {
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
                             true /* impersonate */, true /* allow cookie */, true /* request user */, &authUser))
   {
      ptrConnection->response().setStatusCode(http::status::Unauthorized);
      ptrConnection->writeResponse();
      return;
   }

   if (options().sessionUseFileStorage())
   {
      json::Object forwardParams;
      if (hasLaunchParams)
         forwardParams["launch_parameters"] = launchParamsVal;
      forwardParams["project_id"] = projectId;
      forwardParams["working_directory"] = workingDir;
      forwardParams["workbench"] = editorName;

      if (!openFile.empty() && boost::algorithm::to_lower_copy(editorName) == "jupyter")
         // Today, used for jupyter notebooks only (renaming openFile -> path for rworkspaces)
         forwardParams["path"] = openFile;

      // Tells rworkspaces to return a relative path instead or trying to parse the 'referer'(sic) header
      // since the api's value of referer likely won't match a typical /s/<session-id> pattern. We'll have it
      // return the relative path, or we could turn it into an absolute one using the code for redirects.
      forwardParams["use_prefix"] = false;

      LOG_DEBUG_MESSAGE("Sending new_session_url to rworkspaces: " + authUser + ": " + forwardParams.writeFormatted());

      sendJsonPostRequestToWorkspaces(ptrConnection, kWorkspacesHomeNewSessionUrl, authUser, forwardParams,
                                      boost::bind(handleNewSessionUrlResponse, ptrConnection, launchParamsVal, hasLaunchParams, authUser, startHooks, stopHooks, environment, openFile, _1),
                                      boost::bind(writeErrorResponse, ptrConnection, _1));
   }
   else
   {
      std::string newSessionId, newSessionProjectId, newSessionUrl;
      std::string hostPageUrl = ptrConnection->request().headerValue("referer");
      json::Object launchParams;

      std::string label = editorName + " Session";

      if (hasLaunchParams)
      {
         launchParams = launchParamsVal.getObject();

         Error error = json::getOptionalParam(launchParams, "name", label, &label);
         if (error)
            LOG_DEBUG_MESSAGE("Error getting name from launch params");
      }

      if (projectId.empty())
         projectId = kProjectNoneId;

      error = session_proxy::overlay::allocateNewSessionUrl(authUser, editorName, projectId, workingDir, launchParams, label,
                                                            hostPageUrl, &newSessionId, &newSessionProjectId, &newSessionUrl);
      if (error)
      {
         writeErrorResponse(ptrConnection, error);
         return;
      }

      json::Object launchSessionResult;
      launchSessionResult["project_id"] = newSessionProjectId;

      // Returning the URL here without getRootPrefix prepended unlike the workspaces/model request
      launchSessionResult["url"] = newSessionUrl;
      launchSessionResult["id"] = newSessionId;


      LOG_DEBUG_MESSAGE("New session url: " + newSessionUrl + " for: " + authUser + ":" + newSessionId + " and project: " +
                        newSessionProjectId + + " with params: " + launchParams.write() + " for: " + ptrConnection->request().debugInfo());

      sendApiLaunchSession(ptrConnection, authUser, newSessionId, newSessionProjectId, newSessionUrl, launchParams,
                           hasLaunchParams, startHooks, stopHooks, environment, openFile, launchSessionResult);
   }
}

} // namespace api
} // namespace server
} // namespace rstudio
