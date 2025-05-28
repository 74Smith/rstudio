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

#include "ScimClientErrors.hpp"

#include <core/DateTime.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/Log.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace user_service {

namespace {

Error malformedScimError(ErrorLocation loc, const std::string& message)
{
   auto err = Error(errc::ScimParseError, loc);
   err.addProperty("message", message);
   return err;
}

} // anonymous namespace

ScimClient::ScimClient(SendRequestFunction sendRequest,
                       AttributeOptions openIdOptions,
                       AttributeOptions samlOptions)
    : sendRequest_(sendRequest), openIdOptions_(openIdOptions), samlOptions_(samlOptions)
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
   "Operations": [
      {
         "op": "replace",
         "path": ")" + std::string(kUserExtSchema) + R"(:locked",
         "value": true
      }
   ]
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
   "Operations": [
      {
         "op": "replace",
         "path": ")" + std::string(kUserExtSchema) + R"(:locked",
         "value": false
      }
   ]
})";
   error = patchUser(userId, requestBody);
   if (error)
   {
      return error;
   }

   return Success();
}

Error ScimClient::setAdmin(const std::string& posixName, bool isAdmin) const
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
   "Operations": [
      {
         "op": "replace",
         "path": ")" + std::string(kUserExtSchema) + R"(:admin",
         "value": )" + (isAdmin ? "true" : "false") + R"(
      }
   ]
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
         existingUserResult.error());

   const auto existingUser = existingUserResult.value();
   if (existingUser)
      return existingUser.value();
   
   ScimUser user;
   user.userName = userName;
   return provisionUser(user);
}

Result<ScimUser> ScimClient::ensureUser(const std::string& userName,
                                        json::Object& attributes,
                                        AuthProtocol authProtocol) const
{
   ScimUser user;
   ScimUser existingUser;

   const auto existingUserResult = getUser(userName);
   if (!existingUserResult)
      return Unexpected(existingUserResult.error());

   if (existingUserResult.value())
   {
      user = existingUserResult.value().value();
      existingUser = user;
   }
   else
   {
      user.userName = userName;
   }

   switch (authProtocol)
   {
   case AuthProtocol::OpenId:
      adaptUserFromAttributes(userName, attributes, openIdOptions_, user);
      break;
   case AuthProtocol::Saml:
      adaptUserFromAttributes(userName, attributes, samlOptions_, user);
      break;
   default:
      return Unexpected(Error(errc::UnsupportedAuthProtocol,
                                    ERROR_LOCATION));
   }

   if (existingUser)
   {
      json::Array emails;
      if (user.email != existingUser.email)
      {
         json::Object email;
         email["type"] = "work";
         email["primary"] = true;
         email["value"] = user.email;
         emails.push_back(email);
      }

      json::Object value;
      if (user.displayName != existingUser.displayName)
      {
         value["displayName"] = user.displayName;
      }
      
      json::Object extension;
      if (user.userId != existingUser.userId)
      {
         extension["posixUserId"] = user.userId;
      }
      if (user.posixName != existingUser.posixName)
      {
         extension["posixUserName"] = user.posixName;
      }
      if (user.homeDirectory != existingUser.homeDirectory)
      {
         extension["homeDirectory"] = user.homeDirectory;
      }
      if (extension.getObject().getSize() > 0) 
      {
         value[kUserExtSchema] = extension;
      }

      if (value.getSize() > 0 || emails.getSize() > 0)
      {
         json::Object patch;
         patch["schemas"] = json::Array();
         patch["schemas"].getArray().push_back(
             "urn:ietf:params:scim:api:messages:2.0:PatchOp");
         patch["Operations"] = json::Array();

         if (value.getSize() > 0)
         {
            json::Object operation;
            operation["op"] = "replace";
            operation["value"] = value;
            patch["Operations"].getArray().push_back(operation);
         }
         if (emails.getSize() > 0)
         {
            json::Object operation;
            operation["op"] = "replace";
            operation["path"] = "emails";
            operation["value"] = emails;
            patch["Operations"].getArray().push_back(operation);
         }

         const auto requestBody = patch.write();
         Error error = patchUser(existingUser.id, requestBody);
         if (error)
         {
            return Unexpected(error);
         }
      }

      return user;
   }
   else 
   {
      return provisionUser(user);
   }
}

Result<boost::optional<ScimUser>> ScimClient::getUser(const std::string& userName) const
{
   http::Request getRequest;
   getRequest.setMethod("GET");
   std::string filter = "filter=userName eq \"" + userName + "\"";
   encodeFilter(filter);
   getRequest.setUri("/scim/v2/Users?" + filter);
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
      auto err = Error(
              errc::UserServiceError,
              ERROR_LOCATION);
      err.addProperty(
          "message",
          "Unable to find user, SCIM request failed with status " +
              std::to_string(response.statusCode()) + ": " + response.body());
      return Unexpected(err);
   }

   // Parse the response
   json::Object result;
   error = result.parse(response.body());
   if (error)
   {
      return Unexpected(error);
   }

   if (result.hasMember("totalResults") && result["totalResults"].isInt())
   {
      if (result["totalResults"].getInt() == 0)
      {
         return boost::none;
      }
   }


   if (!result["Resources"].isArray())
      return Unexpected(malformedScimError(
          ERROR_LOCATION, "Resources is not an array: " + result.write()));

   json::Array resources = result["Resources"].getArray();

   if (resources.getSize() != 1)
   {
      return Unexpected(
          Error(errc::TooManyUsersFoundError,
                      ERROR_LOCATION));
   }

   if (!resources[0].isObject())
      return Unexpected(malformedScimError(ERROR_LOCATION,
                                           "Resource is not an object: " +
                                               resources[0].write()));

   json::Object userObject = resources[0].getObject();
   return parseUser(userObject);
}

Result<ScimUser> ScimClient::provisionUser(const ScimUser& user) const
{
   LOG_DEBUG_MESSAGE("Provisioning user: " + user.userName);
   json::Object scimUser;
   json::Array schemas;
   schemas.push_back("urn:ietf:params:scim:schemas:core:2.0:User");
   schemas.push_back(kUserExtSchema);
   scimUser["schemas"] = schemas;

   if (user.userName.empty()) 
   {
          auto err = Error(errc::MissingParamError,
                      ERROR_LOCATION);
          err.addProperty("message",
                          "Unable to provision user, userName is empty");
          return Unexpected(err);
   }
   scimUser["userName"] = user.userName;

   if (!user.email.empty()) 
   {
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

   http::Request postRequest;
   postRequest.setMethod("POST");
   postRequest.setUri("/scim/v2/Users");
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
      auto err = Error(errc::UserServiceError, ERROR_LOCATION);
      err.addProperty("message",
                      "Unable to provision user, SCIM request failed: Status " +
                          std::to_string(response.statusCode()) + ": " +
                          response.body());
      return Unexpected(err);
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

   if (userJson.hasMember("userName") && userJson["userName"].isString())
   {
      user.userName = userJson["userName"].getString();
   }
   else
   {
      return Unexpected(malformedScimError(
          ERROR_LOCATION,
          "userName is missing or not a string: " + userJson.write()));
   }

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
   {
      return Unexpected(malformedScimError(
          ERROR_LOCATION,
          "meta object is missing or invalid: " + userJson.write()));
   }

   if (userJson.hasMember("id") && userJson["id"].isString())
   {
      user.id = userJson["id"].getString();
   }
   else
   {
      return Unexpected(malformedScimError(ERROR_LOCATION,
                                           "id is missing or not a string: " +
                                               userJson.write()));
   }

   if (userJson.hasMember("displayName") && userJson["displayName"].isString())
   {
      user.displayName = userJson["displayName"].getString();
   }

   if (userJson.hasMember("emails") && userJson["emails"].isArray())
   {
      json::Array emails = userJson["emails"].getArray();
      if (emails.getSize() > 0)
      {
         json::Object email = emails[0].getObject();
         if (email.hasMember("value") && email["value"].isString())
         {
            user.email = email["value"].getString();
         }
         else
         {
            return Unexpected(malformedScimError(
                ERROR_LOCATION,
                "email value attribute is missing or not a string: " +
                    userJson.write()));
         }
      }
   }

   if (userJson.hasMember("active") && userJson["active"].isBool())
   {
      user.active = userJson["active"].getBool();
   }
   else
   {
      return Unexpected(malformedScimError(
          ERROR_LOCATION,
          "active attribute is missing or not a boolean: " + userJson.write()));
   }

   if (userJson.hasMember(kUserExtSchema) &&
       userJson[kUserExtSchema].isObject())
   {
      json::Object extension = userJson[kUserExtSchema].getObject();

      if (extension.hasMember("posixUserName") &&
          extension["posixUserName"].isString())
      {
         user.posixName = extension["posixUserName"].getString();
      }
      else
      {
         return Unexpected(malformedScimError(
             ERROR_LOCATION,
             "posixUserName attribute is missing or not a string: " +
                 userJson.write()));
      }

      if (extension.hasMember("posixUserId") &&
          extension["posixUserId"].isInt())
      {
         user.userId = extension["posixUserId"].getInt();
      }
      else
      {
         return Unexpected(malformedScimError(
             ERROR_LOCATION,
             "posixUserId attribute is missing or not an integer: " +
                 userJson.write()));
      }

      if (extension.hasMember("homeDirectory") &&
          extension["homeDirectory"].isString())
      {
         user.homeDirectory = extension["homeDirectory"].getString();
      }
      else
      {
         return Unexpected(malformedScimError(
             ERROR_LOCATION,
             "homeDirectory attribute is missing or not a string: " +
                 userJson.write()));
      }

      if (extension.hasMember("locked") && extension["locked"].isBool())
      {
         user.locked = extension["locked"].getBool();
      }
      else
      {
         return Unexpected(malformedScimError(
             ERROR_LOCATION,
             "locked attribute is missing or not a boolean: " +
                 userJson.write()));
      }

      if (extension.hasMember("lastSignIn") &&
          extension["lastSignIn"].isString())
      {
         user.lastSignIn = extension["lastSignIn"].getString();
      }
      else
      {
         return Unexpected(malformedScimError(
             ERROR_LOCATION,
             "lastSignIn attribute is missing or not a string: " +
                 userJson.write()));
      }
   }
   else
      return Unexpected(malformedScimError(
          ERROR_LOCATION,
          "extension object is missing or invalid: " + userJson.write()));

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
   getRequest.setUri("/scim/v2/Users?" + filter);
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
      auto err = Error(errc::UserServiceError, ERROR_LOCATION);
      err.addProperty("message",
                      "Unable to find user, SCIM request failed with status " +
                          std::to_string(response.statusCode()) + ": " +
                          response.body());
      return err;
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
      return malformedScimError(ERROR_LOCATION,
                                "Resources is not an array: " + result.write());
   }

   json::Array resources = result["Resources"].getArray();
   if (resources.getSize() != 1)
   {
      return Error(resources.getSize() == 0 ? errc::UserNotFoundError
                                            : errc::TooManyUsersFoundError,
                   ERROR_LOCATION);
   }

   if (!resources[0].isObject())
   {
      return malformedScimError(ERROR_LOCATION,
                                "Resources is not an object: " +
                                    resources[0].write());
   }

   json::Object user = resources[0].getObject();

   // get username from user
   if (!user[kUserExtSchema].isObject())
   {
      return malformedScimError(
          ERROR_LOCATION,
          std::string(kUserExtSchema) +
              " object is missing or invalid: " + user.write());
   }

   json::Object extension = user[kUserExtSchema].getObject();

   if (!extension["posixUserName"].isString())
   {
      return malformedScimError(ERROR_LOCATION,
                                "posixUserName is missing or not a string: " +
                                    extension.write());
   }

   if (extension["posixUserName"].getString() != posixName)
   {
      return Error(errc::UserMismatchError,
                         ERROR_LOCATION);
   }

   if (!user["id"].isString())
   {
      return malformedScimError(
          ERROR_LOCATION, "id is missing or not a string: " + user.write());
   }

   userId = user["id"].getString();

   return Success();
}

Error ScimClient::patchUser(const std::string& userId, const std::string& patch) const
{
   http::Request patchRequest;
   http::Response response;
   patchRequest.setMethod("PATCH");
   patchRequest.setUri("/scim/v2/Users/" + userId);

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
         auto err = Error(errc::UserServiceError, ERROR_LOCATION);
         err.addProperty("message",
                         "Unable to patch user, SCIM request failed: Status " +
                             std::to_string(response.statusCode()) + ": " +
                             response.body());
         return err;
   }
}


Error ScimClient::deleteUser(const std::string& posixName) const
{
   std::string userId;
   Error error = getUserId(posixName, userId);
   if (error)
   {
      return error;
   }

   http::Request deleteRequest;
   http::Response response;
   deleteRequest.setMethod("DELETE");
   deleteRequest.setUri("/scim/v2/Users/" + userId);
   deleteRequest.setHeader("Content-Type", "application/json");
   deleteRequest.setHeader("Accept", "application/json");

   error = sendRequest_(deleteRequest, &response);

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
         auto err = Error(errc::UserServiceError, ERROR_LOCATION);
         err.addProperty("message",
                         "Unable to delete user, SCIM request failed: Status " +
                             std::to_string(response.statusCode()) + ": " +
                             response.body());
         return err;
   }
}

void ScimClient::adaptUserFromAttributes(const std::string& userName,
                                      json::Object& attributes,
                                      const AttributeOptions& attributeOptions,
                                      ScimUser& user) const
{
   const auto emailAttribute = attributeOptions.emailAttribute;
   if (!emailAttribute.empty())
   {
      if (attributes.hasMember(emailAttribute) &&
          attributes[emailAttribute].isString())
      {
         user.email = attributes[emailAttribute].getString();
      }
   }

   const auto nameAttribute = attributeOptions.nameAttribute;
   if (!nameAttribute.empty())
   {
      if (attributes.hasMember(nameAttribute) &&
          attributes[nameAttribute].isString())
      {
         user.displayName = attributes[nameAttribute].getString();
      }
   }

   const auto userIdAttribute = attributeOptions.posixIdAttribute;
   if (!userIdAttribute.empty())
   {
      if (attributes.hasMember(userIdAttribute) &&
          attributes[userIdAttribute].isString())
      {
         try
         {
            user.userId = boost::lexical_cast<u_int32_t>(
                attributes[userIdAttribute].getString());
         }
         catch (const boost::bad_lexical_cast&)
         {
            LOG_WARNING_MESSAGE(
                "Failed to convert user id attribute to uint32_t: " +
                attributes[userIdAttribute].getString());
         }
      }
   }

   const auto posixName = attributeOptions.posixNameAttribute;
   if (!posixName.empty())
   {
      if (attributes.hasMember(posixName) && attributes[posixName].isString())
      {
         user.posixName = attributes[posixName].getString();
      }
   }

   const auto homeDirAttribute = attributeOptions.homeDirectoryAttribute;
   if (!homeDirAttribute.empty())
   {
      if (attributes.hasMember(homeDirAttribute) &&
          attributes[homeDirAttribute].isString())
      {
         user.homeDirectory = attributes[homeDirAttribute].getString();
      }
   }
}

} // namespace user_service
} // namespace server
} // namespace rstudio
