/*
 * GetSessionApi.cpp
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
   boost::regex expr("[a-z0-9]{8}");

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
                              json::Array& fields, const std::string& sessionId, bool includeJobs,
                              const http::Response& response)
{
   std::string responseBody = response.body();
   json::Value responseVal;
   if (responseVal.parse(responseBody) || !responseVal.isObject())
   {
      Error error = Error(json::errc::Unauthorized, "Response from workspaces request is not a JSON object.", ERROR_LOCATION);
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(ptrConnection->response()));
      ptrConnection->writeResponse();
      return;
   }

   json::Object model = responseVal.getObject();

   json::Array activeSessions;
   if (model.hasMember("sessions"))
   {
      json::Value sessionsVal = model["sessions"];
      if (sessionsVal.isArray())
      {
         if (!sessionId.empty())
         {
            json::Array sessions;
            sessions = sessionsVal.getArray();
            json::Object session = getSpecificSession(sessions, sessionId);
            activeSessions.push_back(session);
         }
         else
            activeSessions = sessionsVal.getArray();
      }
   }

   json::Array filteredJobs;
   if (model.hasMember("jobs") && includeJobs)
   {
      json::Value jobsVal = model["jobs"];
      if (jobsVal.isArray())
      {
         json::Array allJobs = jobsVal.getArray();
         for (json::Value jobVal : allJobs)
         {
            if (!jobVal.isObject())
               continue;
            json::Object job = jobVal.getObject();
            bool skip = false;
            if (job.hasMember("tags"))
            {
               json::Value tagsVal = job["tags"];
               if (tagsVal.isArray())
               {
                  for (json::Value tag : tagsVal.getArray())
                  {
                     // all pwb sessions have this tag, not just rstudio
                     if (tag.isString() && tag.getString() == std::string("rstudio-r-session"))
                     {
                         skip = true;
                         break;
                     }
                  }
               }
            }
            if (!skip)
               filteredJobs.push_back(job);
         }
      }
   }
   
   json::Array result = fetchSessionInfo(activeSessions, fields);

   json::Object resultObj;
   resultObj["sessions"] = result;
   
   json::JsonRpcResponse rpcResponse;
   if (includeJobs)
      resultObj["jobs"] = filteredJobs;

   rpcResponse.setResult(resultObj);

   json::setJsonRpcResponse(rpcResponse, &(ptrConnection->response()));

   LOG_DEBUG_MESSAGE("Reply to get_sessions with: " + std::to_string(result.getSize()) + " sessions for: " + ptrConnection->request().debugInfoFinal());

   ptrConnection->writeResponse();
}

void handleGetSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(ptrConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }
   if (ptrConnection->request().method() != "POST" || request.method != kMethodGetSession)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid request method: " + ptrConnection->request().method() +
                  " " + request.method, ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }
   json::Object params = request.kwparams;

   std::string sessionId;
   std::string username;
   json::Array fields;
   bool includeJobs = false;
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
   if (params.hasMember("include_jobs"))
   {
      json::Value includeJobsVal = params["include_jobs"];
      if (includeJobsVal.isBool())
         includeJobs = includeJobsVal.getBool();
      else
         invalid = true;
   }

   std::string authUser;
   if (!api::validateRequest(ptrConnection, username, Permission::READ, AccessLevel::USER,
                             false /* impersonate */, false /* allow cookie */, true /* require user */, &authUser))
   {
      ptrConnection->response().setStatusCode(http::status::Unauthorized);
      ptrConnection->writeResponse();
      return;
   }
   username = authUser;

   if (invalid)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid parameters to request - expecting required username, optional session_id and fields array",
                  ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }

   LOG_DEBUG_MESSAGE("Sending request to: " kWorkspacesHomeModel " for: " + ptrConnection->request().debugInfo());

   // Using the workspaces/model request here because it processes the job launcher response to update the sessions if
   // necessary. The result is filtered in the handler
   sendGetRequestToWorkspaces(ptrConnection, kWorkspacesHomeModel "?timestamp=0", username,
                              boost::bind(handleSessionRpcResponse, ptrConnection, fields, sessionId, includeJobs, _1),
                              boost::bind(writeErrorResponse, ptrConnection, _1));
}

} // namespace api
} // namespace server
} // namespace rstudio
