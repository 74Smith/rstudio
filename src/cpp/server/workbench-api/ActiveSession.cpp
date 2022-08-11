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

void handleSessionRpcResponse(boost::shared_ptr<core::http::AsyncConnection> ptrConnection, 
                              const http::Response& response)
{
   // do nothing, success!
   // LOG_ERROR_MESSAGE(response.body());
   //json::Array testArray;
   ptrConnection->response().setNoCacheHeaders();
   ptrConnection->response().setContentType("application/json");
   ptrConnection->response().setBody(response.body());
   ptrConnection->writeResponse();
}

void handleSessionRpcError(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                           const Error& error)
{
   // simply log the error if we couldn't perform the session operation
   // this will not make it back to the UI since this call
   // was fire-and-forget
   // LOG_ERROR(error);
   ptrConnection->writeResponse();
}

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
      else if(fieldName == "fields")
      {
         //"fields" is an Json array  
         if (!fieldValue.isArray())
            return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);
         fields = fieldValue.getValue<json::Array>();
      }
   }

   return Success();
}

void activeSessions(boost::shared_ptr<r_util::ActiveSessions>* ppActiveSessions,core::system::User userinfo)
{
   FilePath scratchPath = core::system::xdg::userDataDir(userinfo.getUsername(), userinfo.getHomePath());

   std::shared_ptr<r_util::IActiveSessionsStorage> storage;
   if(options().sessionUseFileStorage())
      storage.reset(new r_util::FileActiveSessionsStorage(scratchPath));
   else
      storage.reset(new r_util::RpcActiveSessionsStorage(userinfo, scratchPath, r_util::RpcActiveSessionsStorage::getDefaultRpcFunc()));

   ppActiveSessions->reset(new r_util::ActiveSessions(storage, scratchPath));
}

json::Object fetchActiveSessionInfoPartial(const std::string& id,boost::shared_ptr<r_util::ActiveSession> session,json::Array& fields)
{
   json::Object responseJson;
   
   for (json::Array::Iterator it =
             fields.begin(); it != fields.end(); ++it)
   {
      std::string fieldName = (*it).getString();
      if (fieldName == r_util::ActiveSession::kWorkbench)
      {
         responseJson[fieldName] = session->editor();
      }
      else if(fieldName == r_util::ActiveSession::kLaunchParameters)
      {
         json::Value launchParamsValue = session->launchParameters();
         if (!launchParamsValue.isNull() && launchParamsValue.isObject()) 
         {
            job_launcher::LaunchParameters launchParams;
            Error error = job_launcher::LaunchParameters::fromJson(launchParamsValue.getObject(), &launchParams);
            if (error)
            {
               LOG_ERROR(error);
            }
            else
            {
               responseJson[r_util::ActiveSession::kLaunchParameters] = launchParams.toJson();
            }   
         }
      }
      else
      {
         std::string fieldValue = session->readProperty(fieldName);         
         if (!fieldValue.empty())
         {
            responseJson[fieldName] = fieldValue;
         }
      }
   }

   return responseJson;
}

// WorkspacesServer.cpp - add new request.method == kWorkspacesGetSessionInfoMethod
// ./session/include/session/SessionWorkspaces.hpp:#define kWorkspacesSessionStatusEventMethod "session_status_event"
// ./session/include/session/SessionWorkspaces.hpp:#define kWorkspacesSessionStatusUpdateMethod "session_status_update"
json::Object fetchActiveSessionInfoAll(const std::string& id,boost::shared_ptr<r_util::ActiveSession> session)
{
   json::Object responseJson;
   responseJson[r_util::ActiveSession::kId] = id;
   json::Value launchParamsValue = session->launchParameters();
   if (!launchParamsValue.isNull() && launchParamsValue.isObject()) 
   {
      job_launcher::LaunchParameters launchParams;
      Error error = job_launcher::LaunchParameters::fromJson(launchParamsValue.getObject(), &launchParams);
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         responseJson[r_util::ActiveSession::kLaunchParameters] = launchParams.toJson();
      }   
   }

   responseJson[r_util::ActiveSession::kCreated] = session->created();
   responseJson[r_util::ActiveSession::kActivityState] = session->activityState();
   responseJson[r_util::ActiveSession::kLastStateUpdated] = session->lastStateUpdated();
   responseJson[r_util::ActiveSession::kLabel] = session->label();
   responseJson[r_util::ActiveSession::kDisplayName] = session->label();
   responseJson[r_util::ActiveSession::kProject] = session->project();
   responseJson[r_util::ActiveSession::kRunning] = session->running();
   responseJson[r_util::ActiveSession::kWorkingDir] = session->workingDir();
   responseJson[r_util::ActiveSession::kExecuting] = session->executing();
   responseJson[r_util::ActiveSession::kSavePromptRequired] = session->savePromptRequired();
   responseJson[r_util::ActiveSession::kLastUsed] = session->lastUsed();
   responseJson[r_util::ActiveSession::kRVersion] = session->rVersion();
   responseJson[r_util::ActiveSession::kRVersionLabel] = session->rVersionLabel();
   responseJson[r_util::ActiveSession::kRVersionHome] = session->rVersionHome();
   responseJson[r_util::ActiveSession::kSuspendSize] = session->suspendSize();
   responseJson[r_util::ActiveSession::kWorkbench] = session->editor();
   
   return responseJson;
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
   Error errorParse = parseJsonRquest(ptrConnection,user,fields);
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
   params["user"] = user;
   if(isId(regId))
   {
      params["id"] = id;
   }

   server::workspaces::sendMethodToWorkspaces(
                  ptrConnection->ioService(),
                  user,
                  kWorkspacesGetSessionInfoMethod,
                  params,
                  boost::bind(handleSessionRpcResponse, ptrConnection, _1),
                  boost::bind(handleSessionRpcError, ptrConnection, _1));

   //ptrConnection->writeResponse();
   return;

   //active session
   boost::shared_ptr<r_util::ActiveSessions> sessions;
   activeSessions(&sessions,userInfo);

   if(isId(regId))
   {
      // // boost::shared_ptr<r_util::ActiveSession> session = sessions->get(id);
      // json::Object responseJson;
      // // if(fields.isEmpty())
      // // {
      // //    responseJson = fetchActiveSessionInfoAll(id,session);
      // // }
      // // else
      // // {
      // //    responseJson = fetchActiveSessionInfoPartial(id,session,fields);
      // // }

      // ptrConnection->response().setNoCacheHeaders();
      // ptrConnection->response().setContentType("application/json");
      // std::stringstream str;
      // responseJson.writeFormatted(str);
      // ptrConnection->response().setBody(str);
      // ptrConnection->writeResponse();
   }
   else
   {
      //return an arrray of all session
      ptrConnection->writeResponse();
   }
}

void handleActiveSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   handleV1ActiveSessionRequest(ptrConnection);
} 

void handleV1ActiveSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   writeResponse(ptrConnection);
}

} // namespace active_session
} // namespace external_api
} // namespace server
} // namespace rstudio
