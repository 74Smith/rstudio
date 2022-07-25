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


// #include "ActiveSession.hpp"

// #include <boost/algorithm/string.hpp>

// #include <server/ServerUriHandlers.hpp>

// #include <core/json/JsonRpc.hpp>

// #include <core/http/Request.hpp>
// #include <core/http/Response.hpp>

// #include "../JobLauncherVerification.hpp"
// #include "../ServerJobLauncher.hpp"
// #include "../ServerJobLauncherParams.hpp"
// #include "../ServerSessionLauncher.hpp"

// #include <core/FileSerializer.hpp>
// #include <core/r_util/RActiveSessions.hpp>
// #include <core/system/Environment.hpp>
// #include <core/system/PosixUser.hpp>
// #include <core/system/Xdg.hpp>

// #include <server/DBActiveSessionsStorage.hpp>
// #include <server/jupyter/Jupyter.hpp>
// #include <server/vscode/VSCode.hpp>
// #include <server/ServerObject.hpp>
// #include <server/ServerOptionsOverlay.hpp>
// #include <server/ServerProcessMonitor.hpp>
// #include <server/session/ServerSessionManager.hpp>
// #include <server/session/ServerSessionProxy.hpp>

// #include <session/SessionConstants.hpp>

// using namespace rstudio::core;
// using namespace boost::placeholders;

// namespace rstudio {

// namespace server {

// namespace external_api {

// namespace active_session{

// bool allIsNum(const std::string& id)
// {
//    for(int i = 0; i < id.size(); ++i)
//    {
//       int num = (int)id[i];
//       if(num >= 48 && num <= 57) continue;
//       else return false;
//    }
//    return true;   
// }

// Error parseJsonRquest(const std::string& input,std::string& user,json::Array& fields)
// {
//    try 
//    {
//       json::Value var;
//       if (var.parse(input) || !var.isObject())
//       {
//          return Error(json::errc::InvalidRequest, ERROR_LOCATION);
//       }

//       // extract the fields
//       const json::Object& requestObject = var.getObject();
//       for (json::Object::Iterator it =
//             requestObject.begin(); it != requestObject.end(); ++it)
//       {
//          std::string fieldName = (*it).getName();
//          json::Value fieldValue = (*it).getValue();
         
//          if (fieldName == "user")
//          {
//             if (!fieldValue.isString())
//                return Error(json::errc::InvalidRequest, ERROR_LOCATION);
//             user = fieldValue.getString();
//          }
//          else if(fieldName == "fields")
//          {
//             if (!fieldValue.isArray())
//                return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);
//             fields = fieldValue.getValue<json::Array>();
//          }
         
//          return Success();
//       }
//    }
//    catch(const std::exception& e)
//    {
//       Error error = Error(json::errc::ParseError, ERROR_LOCATION);
//       error.addProperty("exception", e.what());
//       return error;
//    }
// }

// void activeSessions(boost::shared_ptr<r_util::ActiveSessions>* ppActiveSessions,core::system::User userinfo)
// {
//    FilePath scratchPath = core::system::xdg::userDataDir(userinfo.getUsername(), userinfo.getHomePath());

//    std::shared_ptr<r_util::IActiveSessionsStorage> storage;
//    if(options().sessionUseFileStorage())
//       storage.reset(new r_util::FileActiveSessionsStorage(scratchPath));
//    else
//       storage.reset(new storage::DBActiveSessionsStorage(userinfo));

//    *ppActiveSessions = boost::shared_ptr<r_util::ActiveSessions>(new r_util::ActiveSessions(storage, scratchPath));
// }

// void writeResponse(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
// {
//    //get uri
//    const std::string& uri = ptrConnection->request().uri();

//    std::vector<std::string> uriParts;
//    boost::split(uriParts, uri, boost::is_any_of("/"));

//    //extract the id from uriParts
//    std::string id = uriParts.back();
   
//    //parse the request body
//    std::string user;
//    json::Array fields;
//    Error error = parseJsonRquest(ptrConnection->request().body(),user,fields);
//    if (error)
//    {
//       json::setJsonRpcError(error, &ptrConnection->response());
//       ptrConnection->writeResponse();
//       return;
//    }

//    //is there a situation that user attribute will be empty?
//    /*if(user.empty())
//    {
//       json::setJsonRpcError(error, &ptrConnection->response());
//       ptrConnection->writeResponse();
//       return;
//    }*/

//    //we have specific id and username, create the user name
//    core::system::User userInfo;
//    Error error = core::system::User::getUserFromIdentifier(user, userInfo);
//    if (error)
//    {
//       json::setJsonRpcError(error, &ptrConnection->response());
//       ptrConnection->writeResponse();
//       return;
//    }

//    //active session
//    boost::shared_ptr<r_util::ActiveSessions> sessions;
//    activeSessions(&sessions,userInfo);

//    if(allIsNum(id))
//    {

      
//    }
//    else
//    {

      
//    }
// }

// void handleActiveSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
// {
   
   
// } 

// void handleV1ActiveSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
// {
   

// }

// } // namespace active_session
// } // namespace external_api
// } // namespace server
// } // namespace rstudio

