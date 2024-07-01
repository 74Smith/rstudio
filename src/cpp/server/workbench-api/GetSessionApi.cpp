/*
 * GetSessionApi.cpp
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

#include "GetSessionApi.hpp"
#include "WorkbenchApi.hpp"

#include <server/auth/api/AuthToken.hpp>
#include <server/auth/api/AuthTokenStore.hpp>

#include <boost/regex.hpp>

#include <core/r_util/RSessionContext.hpp>
#include <session/SessionWorkspaces.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace api {

bool isSessionId(const std::string& id)
{
   boost::regex expr("session\\/[a-z0-9]{8}");

   return boost::regex_match(id, expr);
}

std::string getSessionId(json::Object& session)
{
   std::string id;
   if (session.hasMember("id"))
   {
      json::Value idValue = session["id"];
      if (idValue.isString())
         id = idValue.getString();
   }

   return id;
}

json::Object getSpecificSession(json::Array& sessions, const std::string& sessionId)
{
   for (json::Array::Iterator it =
             sessions.begin(); it != sessions.end(); ++it)
   {
      json::Object session = (*it).getObject();
      std::string cId = getSessionId(session);
      if (cId == sessionId)
         return session;
   }
   
   return json::Object();
}

json::Array fetchSessionInfo(json::Array& sessions, json::Array& fields)
{
   if (fields.isEmpty())
   {
      return sessions;
   }

   json::Array result;
   for (json::Array::Iterator itSession =
             sessions.begin(); itSession != sessions.end(); ++itSession)
   {
      json::Object session = (*itSession).getObject();
      json::Object responseJson;

      for (json::Array::Iterator itFields =
             fields.begin(); itFields != fields.end(); ++itFields)
      {
         std::string fieldName = (*itFields).getString();
         if(session.hasMember(fieldName))
         {
            responseJson[fieldName] = session[fieldName];
         }
      }

      result.push_back(responseJson);
   }

   return result;
}

void handleSessionRpcResponse(boost::shared_ptr<core::http::AsyncConnection> ptrConnection, 
                              json::Array& fields, const std::string& sessionId,const http::Response& response)
{
   std::string responseBody = response.body();
   json::Array responseVar;
   if (responseVar.parse(responseBody) || !responseVar.isArray())
   {
      Error error = Error(json::errc::Unauthorized, "responseBody parse failed.", ERROR_LOCATION);
      LOG_ERROR(error);
      return;
   }

   json::Array sessions = responseVar.getArray();   
   json::Array activeSessions;
   if (!sessionId.empty())
   {
      json::Object session = getSpecificSession(sessions, sessionId);
      activeSessions.push_back(session);
   }
   else
   {
      activeSessions = sessions;
   }
   
   json::Array result = fetchSessionInfo(activeSessions, fields);
   
   json::JsonRpcResponse rpcResponse;
   rpcResponse.setResult(true);
   rpcResponse.setField("sessions", result);
   json::setJsonRpcResponse(rpcResponse, &(ptrConnection->response()));
   ptrConnection->writeResponse();
}

void writeErrorResponse(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                        const Error& error)
{
   LOG_ERROR(error);
   ptrConnection->writeError(error);
}

void handleGetSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(ptrConnection->request().body(), &request);
   if (error || ptrConnection->request().method() != "POST")
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }
   json::Object params = request.kwparams;

   std::string sessionId;
   std::string username;
   json::Array fields;
   bool invalid = false;
   if (params.hasMember("session_id"))
   {
      json::Value sessionVal = params["session_id"];
      if (sessionVal.isString())
         sessionId = sessionVal.getString();
      else
         invalid = true;
      if (!isSessionId(sessionId))
         invalid = true;
   }
   // If not set, will use the api token's user
   if (params.hasMember("user"))
   {
      json::Value userVal = params["user"];
      if (userVal.isString())
         username = userVal.getString();
      else
         invalid = true;
   }
   if (params.hasMember("fields"))
   {
      json::Value fieldsVal = params["fields"];
      if (fieldsVal.isArray())
         fields = fieldsVal.getArray();
      else
         invalid = true;
   }

   std::string authUser;
   if (!api::validateRequest(ptrConnection, username, Permission::READ, false /* allow cookie */, &authUser))
   {
      ptrConnection->response().setStatusCode(http::status::Unauthorized);
      ptrConnection->writeResponse();
      return;
   }

   if (username.empty())
      username = authUser;

   core::system::User user;
   error = core::system::User::getUserFromIdentifier(username, user);
   if (error)
   {
      json::setJsonRpcError(error, &ptrConnection->response());
      ptrConnection->writeResponse();
      return;
   }
   username = user.getUsername(); // Switch to canonical username

   if (invalid)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid parameters to request - expecting required username, optional session_id and fields array",
                  ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }

   json::Object forwardParams;
   forwardParams["user"] = username;

   sendRequestToWorkspaces(ptrConnection, kWorkspacesGetSessionInfoMethod, username, forwardParams,
                           boost::bind(handleSessionRpcResponse, ptrConnection, fields, sessionId, _1),
                           boost::bind(writeErrorResponse, ptrConnection, _1));
}

} // namespace api
} // namespace server
} // namespace rstudio
