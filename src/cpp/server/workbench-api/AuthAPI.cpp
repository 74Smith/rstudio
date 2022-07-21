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

#include "AuthAPI.hpp"

#include <server/ServerUriHandlers.hpp>

#include <shared_core/json/Json.hpp>

#include <sstream>
#include <vector>

#include <server_core/http/SecureCookie.hpp>
#include <core/DateTime.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/Base64.hpp>
//#include <Header.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server{
namespace auth_api{

//constructor
Auth::Auth()
{

}

//Destructor
Auth::~Auth()
{

}

void Auth::setAuthToken(std::string token)
{
   this->authToken = token;
}

const std::string& Auth::getAuthToken() const
{
   return this->authToken;
}

Error Auth::createAuthToken(boost::shared_ptr<core::http::AsyncConnection> ptrConnection, Auth* pAuthToken)
{
   http::Headers headers = ptrConnection->request().headers();
   //iterate the Headers to get name and value,and then extract the token
   std::string name = "Authorization";
   std::string token = http::headerValue(headers,name);
   //Divide Bearer and 
   int prefix = token.find(' ')+1;
   token = token.substr(prefix,token.size()-prefix);

   //extract the parts from token
   std::vector<std::string> parts;
   boost::split(parts,token,boost::is_any_of("."));

   if(parts.size() < 3)
   {
      return Error(json::errc::InvalidRequest, ERROR_LOCATION);
   }


   std::string header = parts[0];
   std::string payload = parts[1];
   std::string signature = parts[2];

   std::string tokenBody = header+"."+payload;
   std::string calculatedChecksum;

   Error error = core::http::secure_cookie::hashWithSecureKey(tokenBody,&calculatedChecksum);
   if(error)
   {
      return error;
   }
   
   //can't be authorized
   if(calculatedChecksum != signature)
   {
      return Error(json::errc::Unauthorized, ERROR_LOCATION);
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
      return Error(json::errc::InvalidRequest, ERROR_LOCATION);
   }
   json::Object headerObj = headerVar.getObject();

   json::Value payloadVar;
   if (payloadVar.parse(payloadOutput) || !payloadVar.isObject())
   {
      return Error(json::errc::InvalidRequest, ERROR_LOCATION);
   }
   json::Object payloadObj = payloadVar.getObject();

   //decide is expired or not
   std::string expTime;
   for (json::Object::Iterator it =
             payloadObj.begin(); it != payloadObj.end(); ++it)
   {
      std::string fieldName = (*it).getName();
      json::Value fieldValue = (*it).getValue();

      if(fieldName == "exp")
      {
         if (!fieldValue.isString())
            return Error(json::errc::InvalidRequest, ERROR_LOCATION);
         expTime = fieldValue.getString();
      }
   }

   double now = core::date_time::millisecondsSinceEpoch();
   if(std::stod(expTime) < now)
   {

      return Error(json::errc::ParamInvalid, ERROR_LOCATION);
   }
   
   //set the authtoken
   std::string authToken;
   for (json::Object::Iterator it =
             payloadObj.begin(); it != payloadObj.end(); ++it)
   {
      std::string fieldName = (*it).getName();
      json::Value fieldValue = (*it).getValue();

      if(fieldName == "scope")
      {
         if (!fieldValue.isString())
            return Error(json::errc::InvalidRequest, ERROR_LOCATION);
         authToken = fieldValue.getString();
      }
   }
   
   pAuthToken->setAuthToken(authToken);

   return Success();
}

//
bool Auth::isAuthorized(const std::string& uri)
{
   std::string token = Auth::getAuthToken();
   
   std::vector<std::string> parts;
   boost::split(parts,token,boost::is_any_of(" "));

   for(std::string& part : parts)
   {

      std::vector<std::string> uriAndAuth;
      boost::split(uriAndAuth,part,boost::is_any_of(":"));
      if(uriAndAuth[0] == uri)
      {
         return true;
      }
   }

   return false;
}

} // namespace auth_api
} // namespace server
} // namespace rstudio