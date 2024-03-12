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

Error ScimClient::lockUser(const std::string& username) const
{
   std::string userId;
   Error error = getUserId(username, userId);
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

Error ScimClient::unlockUser(const std::string& username) const
{
   std::string userId;
   Error error = getUserId(username, userId);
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

Error ScimClient::updateLastSignIn(const std::string& username, const boost::posix_time::ptime& signInTime) const
{
   std::string userId;
   Error error = getUserId(username, userId);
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
   LOG_DEBUG_MESSAGE("requestBody: " + requestBody);
   error = patchUser(userId, requestBody);
   if (error)
   {
      return error;
   }

   return Success();
}

void ScimClient::encodeFilter(std::string& filterString) const
{
   boost::replace_all(filterString, " ", "%20");
   boost::replace_all(filterString, "\"", "%22");
}

Error ScimClient::getUserId(const std::string& username, std::string& userId) const
{
   http::Request getRequest;
   getRequest.setMethod("GET");
   std::string filter = "filter=urn:rstudio:params:scim:schemas:extension:"
       "workbench:1.0:User:posixUserName eq \"" +
       username + "\"";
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

   if (extension["posixUserName"].getString() != username)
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
             "Unable to patch user, SCIM request failed with status " +
                 std::to_string(response.statusCode()) + " and body " + response.body(),
             ERROR_LOCATION);
   }
}

} // namespace user_service
} // namespace server
} // namespace rstudio
