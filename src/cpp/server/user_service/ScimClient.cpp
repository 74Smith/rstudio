/*
 * ScimClient.cpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "ScimClient.hpp"

#include <core/DateTime.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/Log.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace user_service {

ScimClient::ScimClient(SendRequestFunction sendRequest)
    : sendRequest_(sendRequest)
{
}

Error ScimClient::lockUser(const std::string& posixName) const
{
   std::string userId;
   Error error = getUserId(posixName, userId);
   if (error)
   {
      return error;
   }

   const auto requestBody = R"(
{
   "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
   "Operations": [{
      "op": "replace",
      "value": {
         "active": false
      }
   }]
})";
   error = patchUser(userId, requestBody);
   if (error)
   {
      return error;
   }

   return Success();
}

Error ScimClient::unlockUser(const std::string& posixName) const
{
   std::string userId;
   Error error = getUserId(posixName, userId);
   if (error)
   {
      return error;
   }

   const auto requestBody = R"(
{
   "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
   "Operations": [{
      "op": "replace",
      "value": {
         "active": true
      }
   }]
})";
   error = patchUser(userId, requestBody);
   if (error)
   {
      return error;
   }

   return Success();
}

Error ScimClient::updateLastSignIn(const std::string& posixName, const boost::posix_time::ptime& signInTime) const
{
   std::string userId;
   Error error = getUserId(posixName, userId);
   if (error)
   {
      return error;
   }

   std::string time = date_time::format(signInTime,
                            date_time::kIso8601Format);

   const auto requestBody = R"(
{
   "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
   "Operations": [{
      "op": "replace",
      "value": {
         ")" + std::string(kUserExtSchema) + R"(": {
            "lastSignIn": ")" + time + R"("
         }
      }
   }]
})";
   error = patchUser(userId, requestBody);
   if (error)
   {
      return error;
   }

   return Success();
}

Result<ScimUser> ScimClient::ensureUser(const std::string& userName) const
{
   const auto existingUserResult = getUser(userName);
   if (!existingUserResult)
      return Unexpected(
          systemError(json::errc::ExecutionError,
                      "Error checking for existing user",
                      existingUserResult.error(),
                      ERROR_LOCATION));

   const auto existingUser = existingUserResult.value();
   if (existingUser)
      return existingUser.value();
   
   LOG_DEBUG_MESSAGE("User " + userName + " not found, provisioning user.");
   ScimUser user;
   user.userName = userName;
   return provisionUser(user);
}

Result<boost::optional<ScimUser>> ScimClient::getUser(const std::string& userName) const
{
   http::Request getRequest;
   getRequest.setMethod("GET");
   std::string filter = "filter=userName eq \"" + userName + "\"";
   encodeFilter(filter);
   getRequest.setUri("/Users?" + filter);
   getRequest.setHeader("Content-Type", "application/json");
   getRequest.setHeader("Accept", "application/json");

   http::Response response;

   Error error = sendRequest_(getRequest, &response);

   if (error)
   {
      return Unexpected(error);
   }

   if (response.statusCode() != http::status::Ok)
   {
      return Unexpected(
          systemError(
              json::errc::ExecutionError,
              "Unable to find user, SCIM response failed with status code " +
                  std::to_string(response.statusCode()),
              ERROR_LOCATION));
   }

   // Parse the response
   json::Object result;
   error = result.parse(response.body());
   if (error)
   {
      return Unexpected(error);
   }

   Error malformedScimResponseError = systemError(
       boost::system::errc::not_supported,
       "SCIM response is malformed",
       ERROR_LOCATION);

   if (result.hasMember("totalResults") && result["totalResults"].isInt())
   {
      if (result["totalResults"].getInt() == 0)
      {
         return boost::none;
      }
   }


   if (!result["Resources"].isArray())
      return Unexpected(malformedScimResponseError);

   json::Array resources = result["Resources"].getArray();

   if (resources.getSize() != 1)
   {
      return Unexpected(
          systemError(boost::system::errc::not_supported,
                      "SCIM response returned more than one user",
                      ERROR_LOCATION));
   }

   if (!resources[0].isObject())
      return Unexpected(malformedScimResponseError);

   json::Object userObject = resources[0].getObject();

   return parseUser(userObject);
}

Result<ScimUser> ScimClient::provisionUser(const ScimUser& user) const
{
   json::Object scimUser;
   json::Array schemas;
   schemas.push_back("urn:ietf:params:scim:schemas:core:2.0:User");
   schemas.push_back(kUserExtSchema);
   scimUser["schemas"] = schemas;

   if (user.userName.empty()) 
   {
      return Unexpected(
          systemError(json::errc::ParamMissing,
                      "Unable to provision user, username is empty",
                      ERROR_LOCATION));
   }
   scimUser["userName"] = user.userName;

   if (!user.email.empty()) {
      scimUser["emails"] = json::Array();
      json::Object email;
      email["type"] = "work";
      email["primary"] = true;
      email["value"] = user.email;
      scimUser["emails"].getArray().push_back(email);
   }

   if (!user.givenName.empty() && !user.familyName.empty())
   {
      scimUser["name"] = json::Object();
      scimUser["name"].getObject()["givenName"] = user.givenName;
      scimUser["name"].getObject()["familyName"] = user.familyName;
   }

   if (!user.displayName.empty())
   {
      scimUser["displayName"] = user.displayName;
   }

   if (!user.password.empty())
   {
      scimUser["password"] = user.password;
   }

   scimUser["active"] = true;

   scimUser[kUserExtSchema] = json::Object();
   if (user.userId != 0)
   {
      scimUser[kUserExtSchema].getObject()["posixUserId"] = user.userId;
   }
   if (!user.posixName.empty())
   {
      scimUser[kUserExtSchema].getObject()["posixUserName"] = user.posixName;
   }
   if (!user.homeDirectory.empty())
   {
      scimUser[kUserExtSchema].getObject()["homeDirectory"] = user.homeDirectory;
   }
   scimUser[kUserExtSchema].getObject()["locked"] = user.locked;
   if (!user.lastSignIn.empty())
   {
      scimUser[kUserExtSchema].getObject()["lastSignIn"] = user.lastSignIn;
   }
   if (scimUser[kUserExtSchema].getObject().getSize() == 0)
   {
      scimUser.erase(kUserExtSchema);
   }

   http::Request postRequest;
   postRequest.setMethod("POST");
   postRequest.setUri("/Users");
   postRequest.setBody(scimUser.write());
   postRequest.setHeader("Content-Type", "application/json");
   postRequest.setHeader("Accept", "application/json");

   http::Response response;

   Error error = sendRequest_(postRequest, &response);

   if (error)
   {
      return Unexpected(error);
   }

   if (response.statusCode() != http::status::Created)
   {
      return Unexpected(
          systemError(boost::system::errc::not_supported,
                      "Unable to provision user, SCIM request failed with status " +
                          std::to_string(response.statusCode()),
                      ERROR_LOCATION));
   }

   json::Object result;
   error = result.parse(response.body());
   if (error)
   {
      return Unexpected(error);
   }

   return parseUser(result);
}


Result<ScimUser> ScimClient::parseUser(json::Object& userJson) const
{
   ScimUser user;
   Error malformedScimResponseError = systemError(
       boost::system::errc::not_supported,
       "SCIM response is malformed",
       ERROR_LOCATION);

      // get username from user
   if (userJson.hasMember("userName") && userJson["userName"].isString())
      user.userName = userJson["userName"].getString();
   else
      return Unexpected(malformedScimResponseError);

   if (userJson.hasMember("meta") && userJson["meta"].isObject())
   {
      json::Object meta = userJson["meta"].getObject();
      if (meta.hasMember("id") && meta["id"].isString())
         user.id = meta["id"].getString();
      if (meta.hasMember("version") && meta["version"].isString())
         user.version = meta["version"].getString();
      if (meta.hasMember("created") && meta["created"].isString())
         user.created = meta["created"].getString();
      if (meta.hasMember("lastModified") && meta["lastModified"].isString())
         user.lastModified = meta["lastModified"].getString();
   }
   else
      return Unexpected(malformedScimResponseError);

   if (userJson.hasMember("id") && userJson["id"].isString())
      user.id = userJson["id"].getString();
   else
      return Unexpected(malformedScimResponseError);

   // get displayName from user
   if (userJson.hasMember("displayName") && userJson["displayName"].isString())
      user.displayName = userJson["displayName"].getString();

   // get email from user
   if (userJson.hasMember("emails") && userJson["emails"].isArray())
   {
      json::Array emails = userJson["emails"].getArray();
      if (emails.getSize() > 0)
      {
         json::Object email = emails[0].getObject();
         if (email.hasMember("value") && email["value"].isString())
            user.email = email["value"].getString();
         else
            return Unexpected(malformedScimResponseError);
      }
   }

   // get active from user
   if (userJson.hasMember("active") && userJson["active"].isBool())
      user.active = userJson["active"].getBool();
   else
      return Unexpected(malformedScimResponseError);

   // get posixName from user
   if (userJson.hasMember(kUserExtSchema) && userJson[kUserExtSchema].isObject())
   {
      json::Object extension = userJson[kUserExtSchema].getObject();
      if (extension.hasMember("posixUserName") && extension["posixUserName"].isString())
         user.posixName = extension["posixUserName"].getString();
      else
         return Unexpected(malformedScimResponseError);
      if (extension.hasMember("posixUserId") && extension["posixUserId"].isInt())
         user.userId = extension["posixUserId"].getInt();
      else 
         return Unexpected(malformedScimResponseError);
      if (extension.hasMember("homeDirectory") && extension["homeDirectory"].isString())
         user.homeDirectory = extension["homeDirectory"].getString();
      else
         return Unexpected(malformedScimResponseError);
      if (extension.hasMember("locked") && extension["locked"].isBool())
         user.locked = extension["locked"].getBool();
      else
         return Unexpected(malformedScimResponseError);
      if (extension.hasMember("lastSignIn") && extension["lastSignIn"].isString())
         user.lastSignIn = extension["lastSignIn"].getString();
      else
         return Unexpected(malformedScimResponseError);
   }
   else
      return Unexpected(malformedScimResponseError);

   return user;
}

void ScimClient::encodeFilter(std::string& filterString) const
{
   boost::replace_all(filterString, " ", "%20");
   boost::replace_all(filterString, "\"", "%22");
}

Error ScimClient::getUserId(const std::string& posixName, std::string& userId) const
{
   http::Request getRequest;
   getRequest.setMethod("GET");
   std::string filter = "filter=urn:rstudio:params:scim:schemas:extension:"
       "workbench:1.0:User:posixUserName eq \"" +
       posixName + "\"";
   encodeFilter(filter);
   getRequest.setUri("/Users?" + filter);
   getRequest.setHeader("Content-Type", "application/json");
   getRequest.setHeader("Accept", "application/json");

   http::Response response;

   Error error = sendRequest_(getRequest, &response);

   if (error)
   {
      return error;
   }

   if (response.statusCode() != http::status::Ok)
   {
      return systemError(
          boost::system::errc::not_supported,
          "Unable to find user, SCIM response failed with status code " +
              std::to_string(response.statusCode()),
          ERROR_LOCATION);
   }

   // Parse the response
   json::Object result;
   error = result.parse(response.body());
   if (error)
   {
      return error;
   }

   if (!result["Resources"].isArray())
   {
      return systemError(boost::system::errc::not_supported,
                         "SCIM response contained no users",
                         ERROR_LOCATION);
   }

   json::Array resources = result["Resources"].getArray();
   if (resources.getSize() != 1)
   {
      return systemError(boost::system::errc::not_supported,
                         "SCIM response returned more than one user",
                         ERROR_LOCATION);
   }

   if (!resources[0].isObject())
   {
      return systemError(boost::system::errc::not_supported,
                         "SCIM response is malformed",
                         ERROR_LOCATION);
   }

   json::Object user = resources[0].getObject();

   // get username from user
   if (!user[kUserExtSchema].isObject())
   {
      return systemError(boost::system::errc::not_supported,
                         "SCIM response is malformed",
                         ERROR_LOCATION);
   }

   json::Object extension = user[kUserExtSchema].getObject();

   if (!extension["posixUserName"].isString())
   {
      return systemError(boost::system::errc::not_supported,
                         "SCIM response is malformed",
                         ERROR_LOCATION);
   }

   if (extension["posixUserName"].getString() != posixName)
   {
      return systemError(boost::system::errc::not_supported,
                         "SCIM response returned wrong user",
                         ERROR_LOCATION);
   }

   if (!user["id"].isString())
   {
      return systemError(boost::system::errc::not_supported,
                         "SCIM response is malformed",
                         ERROR_LOCATION);
   }
   
   userId = user["id"].getString();

   return Success();
}

Error ScimClient::patchUser(const std::string& userId, const std::string& patch) const
{
   http::Request patchRequest;
   http::Response response;
   patchRequest.setMethod("PATCH");
   patchRequest.setUri("/Users/" + userId);

   patchRequest.setBody(patch);
   patchRequest.setHeader("Content-Type", "application/json");
   patchRequest.setHeader("Accept", "application/json");

   Error error = sendRequest_(patchRequest, &response);

   if (error)
   {
      return error;
   }

   switch(response.statusCode())
   {
      case http::status::Ok:
      case http::status::NoContent:
         return Success();
      default:
         return systemError(
             boost::system::errc::not_supported,
             "Unable to patch user, SCIM request failed: Status " +
                 std::to_string(response.statusCode()) + ": " + response.body(),
             ERROR_LOCATION);
   }
}

} // namespace user_service
} // namespace server
} // namespace rstudio
