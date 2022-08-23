/*
 * ActiveSession.cpp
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

#include "ActiveSession.hpp"
#include "AuthToken.hpp"

#include <boost/algorithm/string.hpp>
#include <boost/regex.hpp>

#include <server/ServerUriHandlers.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include "../JobLauncherVerification.hpp"
#include "../ServerJobLauncher.hpp"
#include "../ServerJobLauncherParams.hpp"
#include "../ServerSessionLauncher.hpp"
#include "../ServerJobLauncherParams.hpp"

#include <core/FileSerializer.hpp>
#include <core/system/Environment.hpp>
#include <core/system/PosixUser.hpp>
#include <core/system/Xdg.hpp>

#include <server/DBActiveSessionsStorage.hpp>
#include <server/jupyter/Jupyter.hpp>
#include <server/vscode/VSCode.hpp>
#include <server/ServerObject.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerProcessMonitor.hpp>

#include <server/session/ServerSessionManager.hpp>
#include <server/session/ServerSessionProxy.hpp>

#include <session/SessionConstants.hpp>
#include "../workspaces/Workspaces.hpp"
#include <session/SessionWorkspaces.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace external_api {
namespace active_session{

bool isId(const std::string& id)
{
   boost::regex expr("session\\/[a-z0-9]{8}");

   return boost::regex_match(id, expr);
}

Error parseJsonRquest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                     std::string& user,json::Array& fields)
{
   json::Value var;
   auto testLine = ptrConnection->request().body();
   
   if (var.parse(ptrConnection->request().body()) || !var.isObject())
   {
      return Error(json::errc::InvalidRequest, ERROR_LOCATION);
   }

   // extract the fields
   const json::Object& requestObject = var.getObject();
   for (json::Object::Iterator it =
         requestObject.begin(); it != requestObject.end(); ++it)
   {
      std::string fieldName = (*it).getName();
      json::Value fieldValue = (*it).getValue();

      if (fieldName == "user")
      {
         user = fieldValue.getString();
      }
      else if (fieldName == "fields")
      {
         //"fields" is an Json array  
         if (!fieldValue.isArray())
            return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);
         fields = fieldValue.getValue<json::Array>();
      }
   }

   return Success();
}

std::string getSessionID(json::Object& session)
{
   std::string id;
   for (json::Object::Iterator it =
         session.begin(); it != session.end(); ++it)
   {
      std::string fieldName = (*it).getName();
      json::Value fieldValue = (*it).getValue();
      
      if (fieldName == "id")
      {
         id = fieldValue.getString();
      }
   }

   return id;
}

json::Object getSpecificSession(json::Array& sessions,const std::string& uid)
{
   for (json::Array::Iterator it =
             sessions.begin(); it != sessions.end(); ++it)
   {
      json::Object session = (*it).getObject();
      std::string cId = getSessionID(session);
      if (cId == uid)
      {
         return session;
      }
   }
   
   return json::Object();
}

json::Array fetchActiveSessionInfo(json::Array& sessions,json::Array& fields)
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
                              json::Array& fields, const std::string& uid,const http::Response& response)
{
   std::string responseBody = response.body();
   json::Array responseVar;
   if (responseVar.parse(responseBody) || !responseVar.isArray())
   {
      Error error = Error(json::errc::Unauthorized, 
                   "responseBody parse failed.",
                   ERROR_LOCATION);
      LOG_ERROR(error);
      return;
   }
   json::Array sessions = responseVar.getArray();   
   json::Array cSessions;
   if (!uid.empty())
   {
      json::Object session = getSpecificSession(sessions, uid);
      cSessions.push_back(session);
   }
   else
   {
      cSessions = sessions;
   }
   
   json::Array result = fetchActiveSessionInfo(cSessions, fields);
   
   ptrConnection->response().setNoCacheHeaders();
   ptrConnection->response().setContentType("application/json");
   std::stringstream str;
   result.writeFormatted(str);
   ptrConnection->response().setBody(str);
   ptrConnection->writeResponse();
}

void handleSessionRpcError(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                           const Error& error)
{
   LOG_ERROR(error);
   ptrConnection->writeResponse();
}

void writeResponse(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   const std::string& uri = ptrConnection->request().uri(); 

   std::vector<std::string> uriParts;
   boost::split(uriParts, uri, boost::is_any_of("/"));

   //extract the id from uriParts
   std::string regId = "session/"+uriParts.back();
   std::string id = uriParts.back();

   //parse the request body
   std::string user;
   json::Array fields;
   Error errorParse = parseJsonRquest(ptrConnection, user, fields);
   if (errorParse)
   {
      json::setJsonRpcError(errorParse, &ptrConnection->response());
      ptrConnection->writeResponse();
      return;
   }
   //we have specific id and username, create the user name
   core::system::User userInfo;
   Error errorGetUser = core::system::User::getUserFromIdentifier(user, userInfo);
   if (errorGetUser)
   {
      json::setJsonRpcError(errorGetUser, &ptrConnection->response());
      ptrConnection->writeResponse();
      return;
   }

   json::Object params;
   std::string uid;
   params["user"] = user;

   if (isId(regId))
   {
      uid = id;
   }

   server::workspaces::sendMethodToWorkspaces(
                  ptrConnection->ioService(),
                  user,
                  kWorkspacesGetSessionInfoMethod,
                  params,
                  boost::bind(handleSessionRpcResponse, ptrConnection, fields, uid, _1),
                  boost::bind(handleSessionRpcError, ptrConnection, _1));

}

void handleActiveSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   handleV1ActiveSessionRequest(ptrConnection);
} 

void handleV1ActiveSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   AuthToken auth;
   Error error = AuthToken::parseAuthToken(ptrConnection, &auth);

   if (error)
   {
      LOG_ERROR(error);
      ptrConnection->writeError(error);
      ptrConnection->writeResponse();
      return;
   }

   if (!auth.isAuthorized("session"))
   {
      ptrConnection->response().setStatusCode(http::status::Unauthorized);
      ptrConnection->writeResponse();
      return;
   }

   writeResponse(ptrConnection);
}

} // namespace active_session
} // namespace external_api
} // namespace server
} // namespace rstudio
