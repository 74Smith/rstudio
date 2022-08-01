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

#include <server/ServerUriHandlers.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include "../JobLauncherVerification.hpp"
#include "../ServerJobLauncher.hpp"
#include "../ServerJobLauncherParams.hpp"
#include "../ServerSessionLauncher.hpp"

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

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace external_api {
namespace active_session{

bool allIsNum(const std::string& id)
{
   for(size_t i = 0; i < id.size(); ++i)
   {
      int num = (int)id[i];
      if(num >= 48 && num <= 57) continue;
      else return false;
   }
   return true; 
}

Error parseJsonRquest(const std::string& input,std::string& user,json::Array& fields)
{
   json::Value var;
   if (var.parse(input) || !var.isObject())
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
      storage.reset(new storage::DBActiveSessionsStorage(userinfo));

   *ppActiveSessions = boost::shared_ptr<r_util::ActiveSessions>(new r_util::ActiveSessions(storage, scratchPath));
}

json::Object fetchActiveSessionInfoPartial(const std::string& id,boost::shared_ptr<r_util::ActiveSession> session,json::Array& fields)
{
   json::Object responseJson;
   
   for (json::Array::Iterator it =
             fields.begin(); it != fields.end(); ++it)
   {
      std::string fieldName = (*it).getString();

      if (fieldName == "id")
      {
         responseJson["id"] = id;
      }
      else if (fieldName == "launch_parameters")
      { 
         responseJson["launch_parameters"] = session->kLaunchParameters;
      }
      else if (fieldName == "created")
      {
         responseJson["created"] = session->kCreated;
      }
      else if (fieldName == "activity_state")
      {
         responseJson["activity_state"] = session->kActivityState;
      }
      else if (fieldName == "last_state_updated")
      {
         responseJson["last_state_updated"] = session->kLastStateUpdated;
      }
      else if (fieldName == "label")
      {
         responseJson["label"] = session->kLabel;
      }
      else if (fieldName == "display_name")
      {
         responseJson["display_name"] = "RStudio Session";
      }
      else if (fieldName == "project")
      {
         responseJson["project"] = session->kProject;
      }
      else if (fieldName == "running")
      {
         responseJson["running"] = session->kRunning;
      }
      else if (fieldName == "working_dir")
      {
         responseJson["working_dir"] = session->kWorkingDir;
      }
      else if (fieldName == "executing")
      {
         responseJson["executing"] = session->kExecuting;
      }
      else if (fieldName == "save_prompt_required")
      {
         responseJson["save_prompt_required"] = session->kSavePromptRequired;
      }
      else if (fieldName == "last_used")
      {
         responseJson["last_used"] = session->kLastUsed;
      }
      else if (fieldName == "r_version")
      {
         responseJson["r_version"] = session->kRVersion;
      }
      else if (fieldName == "r_version_label")
      {
         responseJson["r_version_label"] = session->kRVersionLabel;
      }
      else if(fieldName == "r_version_home")
      {
         responseJson["r_version_home"] = session->kRVersionHome;
      }
   }

   return responseJson;
}

json::Object fetchActiveSessionInfoAll(const std::string& id,boost::shared_ptr<r_util::ActiveSession> session)
{
   json::Object responseJson;

   responseJson["id"] = id;
   responseJson["launch_parameters"] = session->kLaunchParameters;
   responseJson["created"] = session->kCreated;
   responseJson["activity_state"] = session->kActivityState;
   responseJson["last_state_updated"] = session->kLastStateUpdated;
   responseJson["label"] = session->kLabel;
   responseJson["display_name"] = "RStudio Session";
   responseJson["project"] = session->kProject;
   responseJson["running"] = session->kRunning;
   responseJson["working_dir"] = session->kWorkingDir;
   responseJson["executing"] = session->kExecuting;
   responseJson["save_prompt_required"] = session->kSavePromptRequired;
   responseJson["last_used"] = session->kLastUsed;
   responseJson["r_version"] = session->kRVersion;
   responseJson["r_version_label"] = session->kRVersionLabel;
   responseJson["r_version_home"] = session->kRVersionHome;

   return responseJson;
}

void writeResponse(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   //get uri
   const std::string& uri = ptrConnection->request().uri();

   std::vector<std::string> uriParts;
   boost::split(uriParts, uri, boost::is_any_of("/"));

   //extract the id from uriParts
   std::string id = uriParts.back();

   //parse the request body
   std::string user;
   json::Array fields;
   Error errorParse = parseJsonRquest(ptrConnection->request().body(),user,fields);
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

   //active session
   boost::shared_ptr<r_util::ActiveSessions> sessions;
   activeSessions(&sessions,userInfo);

   if(allIsNum(id))
   {
      boost::shared_ptr<r_util::ActiveSession> session = sessions->get(id);

      json::Object responseJson;
      if(fields.isEmpty())
      {
         responseJson = fetchActiveSessionInfoAll(id,session);
      }
      else
      {
         responseJson = fetchActiveSessionInfoPartial(id,session,fields);
      }
      
      // Put JSON object into response and send
      ptrConnection->response().setNoCacheHeaders();
      ptrConnection->response().setContentType("application/json");
      std::stringstream str;
      responseJson.writeFormatted(str);
      ptrConnection->response().setBody(str);
      ptrConnection->writeResponse();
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
