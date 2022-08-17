/*
 * AuthAPI.cpp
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

#include "AuthToken.hpp"

#include <server/ServerUriHandlers.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <shared_core/json/Json.hpp>

#include <sstream>
#include <vector>

#include <server_core/http/SecureCookie.hpp>
#include <core/DateTime.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/Base64.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server{
namespace external_api{

//constructor
AuthToken::AuthToken()
{

}

//Destructor
AuthToken::~AuthToken()
{

}

Error AuthToken::parseAuthToken(boost::shared_ptr<core::http::AsyncConnection> ptrConnection, AuthToken* pAuthToken)
{
   //Fetch the headers of ptrConnection
   http::Headers headers = ptrConnection->request().headers();

   //Iterate the Headers to get name and value,and then extract the token
   std::string name = "Authorization";
   std::string token = http::headerValue(headers,name);

   //etract bearer part from token
   std::vector<std::string> bearerParts;
   boost::split(bearerParts,token,boost::is_any_of(" "));

   if (bearerParts.size() != 2)
   {
      return Error(json::errc::InvalidRequest, 
                   "Wrong encoded string format.",
                   ERROR_LOCATION);
   }

   token = bearerParts[1];

   //Extract the parts from token
   std::vector<std::string> parts;
   boost::split(parts,token,boost::is_any_of("."));

   if (parts.size() < 3)
   {
      return Error(json::errc::InvalidRequest, 
                   "the encoded token size should be 3.",
                   ERROR_LOCATION);
   }

   std::string header = parts[0];
   std::string payload = parts[1];
   std::string signature = parts[2];

   std::string tokenBody = header+"."+payload;
   std::string calculatedChecksum;

   Error error = core::http::secure_cookie::hashWithSecureKey(tokenBody,&calculatedChecksum);
   if (error)
   {
      return error;
   }
   
   //compare signature with calculatedChecksum to decide whether authorized or not
   if (calculatedChecksum != signature)
   {
      return Error(json::errc::Unauthorized, 
                   "Invalid signature.",
                   ERROR_LOCATION);
   }
   
   //decode the headers
   std::string headerOutput;
   base64::decode(header,&headerOutput);
   std::string payloadOutput;
   base64::decode(payload,&payloadOutput);
   
   //parse the json into string format
   json::Value headerVar;
   if (headerVar.parse(headerOutput) || !headerVar.isObject())
   {
      return Error(json::errc::Unauthorized, 
                   "header parse failed.",
                   ERROR_LOCATION);
   }
   json::Object headerObj = headerVar.getObject();

   json::Value payloadVar;
   if (payloadVar.parse(payloadOutput) || !payloadVar.isObject())
   {
      return Error(json::errc::Unauthorized, 
                   "signature parse failed.",
                   ERROR_LOCATION);
   }
   json::Object payloadObj = payloadVar.getObject();

   // validation of headers 
   for (json::Object::Iterator it =
             headerObj.begin(); it != headerObj.end(); ++it)
   {
      std::string fieldName = (*it).getName();
      json::Value fieldValue = (*it).getValue();

      if ((fieldName == "alg") && (fieldValue.getString()  != "HS256") )
      {
         return Error(
            json::errc::InvalidRequest, 
            " Wrong alg specified, expected HS256, got " + fieldValue.getString(),
            ERROR_LOCATION);
      }
      else if ((fieldName == "kid") && (fieldValue.getString()  != "1") )
      {
         return Error(
            json::errc::InvalidRequest, 
            " Wrong kid specified, expected 1, got " + fieldValue.getString(),
            ERROR_LOCATION);
      }
   }
   
   // decide is expired or not
   std::string expTime;
   Error errorExpTime = readObject(payloadObj, "exp", expTime);
   if(errorExpTime)
   {
      return errorExpTime;
   }

   double now = core::date_time::millisecondsSinceEpoch();
   double wiggleTime = 5000;
   if (std::stod(expTime) < now + wiggleTime)
   {
      return Error(json::errc::ParamInvalid, 
                   "JWT has expired.",
                   ERROR_LOCATION);
   }
   
   //set the authtoken
   std::string scopeToken;
   for (json::Object::Iterator it =
             payloadObj.begin(); it != payloadObj.end(); ++it)
   {
      std::string fieldName = (*it).getName();
      json::Value fieldValue = (*it).getValue();

      //maybe there will be more scopes in the future
      if (fieldName == "scope")
      {
         scopeToken = fieldValue.getString();
      }
      else if (fieldName == "sub")
      { 
         pAuthToken->sub_ = fieldValue.getString();
      }
      else if (fieldName == "aud")
      {
         pAuthToken->aud_ = fieldValue.getString();
      }
      else if (fieldName == "iss")
      {
         pAuthToken->iss_ = fieldValue.getString();
      }
      else if (fieldName == "iat")
      {
         pAuthToken->iat_ = fieldValue.getString();
      }
      else if (fieldName == "jti")
      {
         pAuthToken->jti_ = fieldValue.getString();
      }
   }
   
   // For now, we should enforce that aud and iss are both workbench
   if (pAuthToken->aud_ != "workbench")
   {
      return Error(json::errc::Unauthorized, 
                  "Wrong aud specified, expected workbench, got " + pAuthToken->aud_,
                  ERROR_LOCATION);
   }
   if (pAuthToken->iss_ != "workbench")
   {
      return Error(json::errc::Unauthorized, 
                  "Wrong iss specified, expected workbench, got " + pAuthToken->iss_,
                  ERROR_LOCATION);
   }
   
   //Extract the scope token
   std::vector<std::string> scopeTokenParts;
   boost::split(scopeTokenParts,scopeToken,boost::is_any_of(" "));

   Scope scope;
   for (std::string& part : scopeTokenParts)
   {
      std::vector<std::string> uriAndAuthParts;
      std::vector<std::string> authAndUserParts;
      boost::split(uriAndAuthParts,part,boost::is_any_of(":"));

      if (uriAndAuthParts.size() != 2)
      {
         return Error(json::errc::InvalidRequest, 
                  "size of Auth parts should be 2.",
                  ERROR_LOCATION);
      }
      
      std::string uri = uriAndAuthParts[0];
      std::string authAndUser = uriAndAuthParts[1];
      //try to extract the username
      boost::split(authAndUserParts,authAndUser,boost::is_any_of("."));
      
      std::string authStatus = authAndUserParts[0];
      std::string authUser;
      if (authAndUserParts.size() == 2)
      {
         authUser = authAndUserParts[1];
      }
      
      if (uri == "version")
      {
         scope.version_ = Scope::status::READ;
         if (!authUser.empty() && ( pAuthToken->sub_ == authUser || authUser == "all") )
         {
            pAuthToken->versionAuth_ = true;
         }
         else
         {
            pAuthToken->versionAuth_ = false;
         }
      }
      else if (uri == "session_info")
      {
         scope.sessionInfo_ = Scope::status::READ;
         if (!authUser.empty() && ( pAuthToken->sub_ == authUser || authUser == "all") )
         {
            pAuthToken->sessionAuth_ = true;
         }
         else
         {
            pAuthToken->sessionAuth_ = false;
         }
      }
      else if (uri == "job_info")
      {
         scope.jobInfo_ = Scope::status::READ;
         if (!authUser.empty() && ( pAuthToken->sub_ == authUser || authUser == "all") )
         {
            pAuthToken->jobInfoAuth_ = true;
         }
         else
         {
            pAuthToken->jobInfoAuth_ = false;
         }
      }
      else if (uri == "configuration_info")
      {
         scope.configurationInfo_ = Scope::status::READ;
         if (!authUser.empty() && ( pAuthToken->sub_ == authUser || authUser == "all") )
         {
            pAuthToken->configurationInfoAuth_ = true;
         }
         else
         {
            pAuthToken->configurationInfoAuth_ = false;
         }
      }
      else if (uri == "environment_info")
      {
         scope.environmentInfo_ = Scope::status::READ;
         if (!authUser.empty() && ( pAuthToken->sub_ == authUser || authUser == "all") )
         {
            pAuthToken->environmentInfoAuth_ = true;
         }
         else
         {
            pAuthToken->environmentInfoAuth_ = false;
         }
      }
      else if (uri == "r_python_version")
      {
         scope.rPythonVersion_ = Scope::status::READ;
         if (!authUser.empty() && ( pAuthToken->sub_ == authUser || authUser == "all") )
         {
            pAuthToken->rPythonVersionAuth_ = true;
         }
         else
         {
            pAuthToken->rPythonVersionAuth_ = false;
         }
      }
      else if (uri == "historical_info")
      {
         scope.historicalInfo_ = Scope::status::READ;
         if (!authUser.empty() && ( pAuthToken->sub_ == authUser || authUser == "all") )
         {
            pAuthToken->historicalInfoAuth_ = true;
         }
         else
         {
            pAuthToken->historicalInfoAuth_ = false;
         }
      }
   }

   pAuthToken->scopes_.push_back(scope);

   return Success();
}

bool AuthToken::isAuthorized(const std::string& uri)
{
   //get the first one:maybe there will be more scopes in the future
   Scope scope = scopes_[0];

   if (uri == "version")
   {
      if (!versionAuth_)
      {
         return false;
      }
      if (scope.version_ == Scope::status::READ)
      {
         return true;
      }
   }

   return false;
}

} // namespace auth_api
} // namespace server
} // namespace rstudio
