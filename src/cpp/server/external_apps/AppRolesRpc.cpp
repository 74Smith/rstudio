/*
 * AppRolesRpc.cpp
 *
 * Copyright (C) 2024 by Posit Software, PBC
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

#include "AppRolesRpc.hpp"
#include "AppRoles.hpp"

#include <core/json/JsonRpc.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace external_apps {

namespace {

struct GetRolesParams
{
   std::string username;
   std::string appName;
};

struct SetInstanceRolesParams
{
   std::string username;
   std::string appName;
   std::string instanceId;
   std::vector<std::string> roles;
};

struct AddRoleParams
{
   std::string username;
   std::string appName;
   std::string instanceId;
   std::string roleName;
   bool isDefault = false;
};

struct RemoveRoleParams
{
   std::string username;
   std::string appName;
   std::string instanceId;
   std::string roleName;
};

void writeErrorResponse(
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    const Error& error)
{
   LOG_ERROR(error);
   json::JsonRpcResponse response;
   response.setError(error);
   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

Result<std::string> parseUsername(json::Object& requestObject)
{

   if (requestObject.hasMember("username"))
   {
      if (!requestObject["username"].isString())
         return Unexpected(
             Error(json::errc::ParamInvalid,
                   "Invalid username parameter for request, must be a string.",
                   ERROR_LOCATION));
      return requestObject["username"].getString();
   }

   return std::string();
}

Result<GetRolesParams> parseGetRolesParams(const json::Array& params)
{
   GetRolesParams getRolesParams;

   if (params.getSize() == 0)
      return getRolesParams;

   json::Value requestValue = params.getValueAt(0);

   if (!requestValue.isObject())
      return Unexpected(Error(json::errc::ParamInvalid,
                              "Invalid parameters for get_roles request.",
                              ERROR_LOCATION));

   json::Object requestObj = requestValue.getObject();

   const auto usernameResult = parseUsername(requestObj);
   if (!usernameResult)
      return Unexpected(usernameResult.error());
   getRolesParams.username = usernameResult.value();

   if (requestObj.hasMember("app_name"))
   {
      if (!requestObj["app_name"].isString())
         return Unexpected(Error(json::errc::ParamInvalid,
                                 "Invalid app_name parameter for get_roles "
                                 "request, must be a string.",
                                 ERROR_LOCATION));
      getRolesParams.appName = requestObj["app_name"].getString();
   }

   return getRolesParams;
}

Result<SetInstanceRolesParams>
parseSetInstanceRolesParams(const json::Array& params)
{
   SetInstanceRolesParams setInstanceRolesParams;

   if (params.getSize() == 0)
      return Unexpected(Error(json::errc::ParamMissing,
                              "Invalid parameters for set_roles request.",
                              ERROR_LOCATION));

   json::Value requestValue = params.getValueAt(0);

   if (!requestValue.isObject())
      return Unexpected(Error(json::errc::ParamInvalid,
                              "Invalid parameters for set_roles request.",
                              ERROR_LOCATION));

   json::Object requestObj = requestValue.getObject();

   const auto usernameResult = parseUsername(requestObj);
   if (!usernameResult)
      return Unexpected(usernameResult.error());
   setInstanceRolesParams.username = usernameResult.value();

   if (requestObj.hasMember("app_name"))
   {
      if (!requestObj["app_name"].isString())
         return Unexpected(Error(json::errc::ParamInvalid,
                                 "Invalid app_name parameter for set_roles "
                                 "request, must be a string.",
                                 ERROR_LOCATION));
      setInstanceRolesParams.appName = requestObj["app_name"].getString();
   }
   else
      return Unexpected(
          Error(json::errc::ParamMissing,
                "Missing app_name parameter for set_roles request.",
                ERROR_LOCATION));

   if (requestObj.hasMember("instance_id"))
   {
      if (!requestObj["instance_id"].isString())
         return Unexpected(Error(json::errc::ParamInvalid,
                                 "Invalid instance_id parameter for set_roles "
                                 "request, must be a string.",
                                 ERROR_LOCATION));
      setInstanceRolesParams.instanceId =
          requestObj["instance_id"].getString();
   }
   else
      return Unexpected(
          Error(json::errc::ParamMissing,
                "Missing instance_id parameter for set_roles request.",
                ERROR_LOCATION));

   if (requestObj.hasMember("roles"))
   {
      if (!requestObj["roles"].isArray())
         return Unexpected(Error(json::errc::ParamInvalid,
                                 "Invalid roles parameter for set_roles "
                                 "request, must be an array of strings.",
                                 ERROR_LOCATION));
      json::Array rolesArray = requestObj["roles"].getArray();
      for (const auto& value : rolesArray)
      {
         if (!value.isString())
            return Unexpected(Error(json::errc::ParamInvalid,
                                    "Invalid role parameter for set_roles "
                                    "request," + value.write() + " must be a string.",
                                    ERROR_LOCATION));
         setInstanceRolesParams.roles.push_back(value.getString());
      }
   }
   else
      return Unexpected(Error(json::errc::ParamMissing,
                              "Missing roles parameter for set_roles request.",
                              ERROR_LOCATION));

   return setInstanceRolesParams;
}

Result<AddRoleParams> parseAddRoleParams(const json::Array& params)
{
   AddRoleParams addRoleParams;

   if (params.getSize() == 0)
      return Unexpected(Error(json::errc::ParamMissing,
                              "Missing parameters for add_role request.",
                              ERROR_LOCATION));

   json::Value requestValue = params.getValueAt(0);

   if (!requestValue.isObject())
      return Unexpected(Error(json::errc::ParamInvalid,
                              "Invalid parameters for add_role request.",
                              ERROR_LOCATION));

   json::Object requestObj = requestValue.getObject();

   const auto usernameResult = parseUsername(requestObj);
   if (!usernameResult)
      return Unexpected(usernameResult.error());
   addRoleParams.username = usernameResult.value();

   if (requestObj.hasMember("app_name"))
   {
      if (!requestObj["app_name"].isString())
         return Unexpected(Error(json::errc::ParamInvalid,
                                 "Invalid app_name parameter for add_role "
                                 "request, must be a string.",
                                 ERROR_LOCATION));
      addRoleParams.appName = requestObj["app_name"].getString();
   }
   else
      return Unexpected(
          Error(json::errc::ParamMissing,
                "Missing app_name parameter for add_role request.",
                ERROR_LOCATION));

   if (requestObj.hasMember("instance_id"))
   {
      if (!requestObj["instance_id"].isString())
         return Unexpected(Error(json::errc::ParamInvalid,
                                 "Invalid instance_id parameter for add_role "
                                 "request, must be a string.",
                                 ERROR_LOCATION));
      addRoleParams.instanceId = requestObj["instance_id"].getString();
   }
   else
      return Unexpected(
          Error(json::errc::ParamMissing,
                "Missing instance_id parameter for add_role request.",
                ERROR_LOCATION));

   if (requestObj.hasMember("role_name"))
   {
      if (!requestObj["role_name"].isString())
         return Unexpected(Error(json::errc::ParamInvalid,
                                 "Invalid role_name parameter for add_role "
                                 "request, must be a string.",
                                 ERROR_LOCATION));
      addRoleParams.roleName = requestObj["role_name"].getString();
   }
   else
      return Unexpected(
          Error(json::errc::ParamMissing,
                "Missing role_name parameter for add_role request.",
                ERROR_LOCATION));

   if (requestObj.hasMember("is_default"))
   {
      if (!requestObj["is_default"].isBool())
         return Unexpected(Error(json::errc::ParamInvalid,
                                 "Invalid is_default parameter for add_role "
                                 "request, must be a boolean.",
                                 ERROR_LOCATION));
      addRoleParams.isDefault = requestObj["is_default"].getBool();
   }
   else
   {
      addRoleParams.isDefault = false;
   }
   
   return addRoleParams;
}

Result<RemoveRoleParams> parseRemoveRoleParams(const json::Array& params)
{
   RemoveRoleParams removeRoleParams;

   if (params.getSize() == 0)
      return Unexpected(Error(json::errc::ParamMissing,
                              "Missing parameters for remove_role request.",
                              ERROR_LOCATION));

   json::Value requestValue = params.getValueAt(0);

   if (!requestValue.isObject())
      return Unexpected(Error(json::errc::ParamInvalid,
                              "Invalid parameters for remove_role request.",
                              ERROR_LOCATION));

   json::Object requestObj = requestValue.getObject();

   const auto usernameResult = parseUsername(requestObj);
   if (!usernameResult)
      return Unexpected(usernameResult.error());
   removeRoleParams.username = usernameResult.value();

   if (requestObj.hasMember("app_name"))
   {
      if (!requestObj["app_name"].isString())
         return Unexpected(Error(json::errc::ParamInvalid,
                                 "Invalid app_name parameter for remove_role "
                                 "request, must be a string.",
                                 ERROR_LOCATION));
      removeRoleParams.appName = requestObj["app_name"].getString();
   }
   else
      return Unexpected(
          Error(json::errc::ParamMissing,
                "Missing app_name parameter for remove_role request.",
                ERROR_LOCATION));

   if (requestObj.hasMember("instance_id"))
   {
      if (!requestObj["instance_id"].isString())
         return Unexpected(
             Error(json::errc::ParamInvalid,
                   "Invalid instance_id parameter for remove_role "
                   "request, must be a string.",
                   ERROR_LOCATION));
      removeRoleParams.instanceId = requestObj["instance_id"].getString();
   }
   else
      return Unexpected(
          Error(json::errc::ParamMissing,
                "Missing instance_id parameter for remove_role request.",
                ERROR_LOCATION));

   if (requestObj.hasMember("role_name"))
   {
      if (!requestObj["role_name"].isString())
         return Unexpected(Error(json::errc::ParamInvalid,
                                 "Invalid role_name parameter for remove_role "
                                 "request, must be a string.",
                                 ERROR_LOCATION));
      removeRoleParams.roleName = requestObj["role_name"].getString();
   }
   else
      return Unexpected(
          Error(json::errc::ParamMissing,
                "Missing role_name parameter for remove_role request.",
                ERROR_LOCATION));

   return removeRoleParams;
}

Result<std::string> validateRequestUsername(const std::string& handlerUsername,
                                            const std::string& paramsUsername)
{
   const auto username =
       paramsUsername.empty() ? handlerUsername : paramsUsername;
   if (username == "root")
   {
      return Unexpected(
          Error(json::errc::ParamMissing,
                "Missing username parameter for get_roles request.",
                ERROR_LOCATION));
   }
   else if (handlerUsername != "root" && username != handlerUsername)
   {
      return Unexpected(Error(json::errc::Unauthorized,
                              "Unauthorized to access roles for other users.",
                              ERROR_LOCATION));
   }
   return username;
}
} // anonymous namespace

void getRolesHandler(const std::string& username,
                     boost::shared_ptr<core::http::AsyncConnection> pConnection,
                     IAppRolesStore& store)
{
   json::JsonRpcRequest request;
   Error error =
       json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   const auto result = parseGetRolesParams(request.params);
   if (!result)
   {
      writeErrorResponse(pConnection, result.error());
      return;
   }

   const auto params = result.value();

   const auto usernameResult =
       validateRequestUsername(username, params.username);
   if (!usernameResult)
   {
      writeErrorResponse(pConnection, usernameResult.error());
      return;
   }

   const auto rolesResult =
       store.getRoles(usernameResult.value(), params.appName);
   if (!rolesResult)
   {
      writeErrorResponse(pConnection, rolesResult.error());
      return;
   }

   json::JsonRpcResponse response;
   json::Object roles;
   for (const auto& role : rolesResult.value())
   {
      if (!roles.hasMember(role.appName))
         roles[role.appName] = json::Object{};

      if (!roles[role.appName].getObject().hasMember(role.instanceId))
         roles[role.appName].getObject()[role.instanceId] = json::Array{};

      json::Object roleObj;
      roleObj["role_name"] = role.name;
      roleObj["is_default"] = role.isDefault;
      roles[role.appName].getObject()[role.instanceId].getArray().push_back(
          roleObj);
   }
   response.setResult(true);
   response.setField("roles", roles);
   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

void setInstanceRolesHandler(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    IAppRolesStore& store)
{
   json::JsonRpcRequest request;
   Error error =
       json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   const auto result = parseSetInstanceRolesParams(request.params);
   if (!result)
   {
      writeErrorResponse(pConnection, result.error());
      return;
   }

   const auto params = result.value();

   const auto usernameResult =
       validateRequestUsername(username, params.username);
   if (!usernameResult)
   {
      writeErrorResponse(pConnection, usernameResult.error());
      return;
   }

   error = store.setInstanceRoles(usernameResult.value(),
                                 params.appName,
                                 params.instanceId,
                                 params.roles);
   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   json::JsonRpcResponse response;
   response.setResult(true);
   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

void addRoleHandler(const std::string& username,
                    boost::shared_ptr<core::http::AsyncConnection> pConnection,
                    IAppRolesStore& store)
{
   json::JsonRpcRequest request;
   Error error =
       json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   const auto result = parseAddRoleParams(request.params);
   if (!result)
   {
      writeErrorResponse(pConnection, result.error());
      return;
   }

   const auto params = result.value();

   const auto usernameResult =
       validateRequestUsername(username, params.username);
   if (!usernameResult)
   {
      writeErrorResponse(pConnection, usernameResult.error());
      return;
   }

   Role role(
       params.appName, params.roleName, params.instanceId, params.isDefault);
   error = store.addRole(usernameResult.value(), role);
   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   json::JsonRpcResponse response;
   response.setResult(true);
   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

void removeRoleHandler(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    IAppRolesStore& store)
{
   json::JsonRpcRequest request;
   Error error =
       json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   const auto result = parseRemoveRoleParams(request.params);
   if (!result)
   {
      writeErrorResponse(pConnection, result.error());
      return;
   }

   const auto params = result.value();

   const auto usernameResult =
       validateRequestUsername(username, params.username);
   if (!usernameResult)
   {
      writeErrorResponse(pConnection, usernameResult.error());
      return;
   }

   Role role(params.appName, params.roleName, params.instanceId);
   error = store.removeRole(usernameResult.value(), role);
   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   json::JsonRpcResponse response;
   response.setResult(true);
   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

} // namespace external_apps
} // namespace server
} // namespace rstudio
