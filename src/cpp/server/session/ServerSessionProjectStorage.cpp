/*
 * ServerSessionProjectStorage.cpp
 *
 * Copyright (C) 2026 by Posit Software, PBC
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

#include <server/session/ServerSessionProjectStorage.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/session/ServerSessionRpc.hpp>
#include <server/DBSessionStoragePolicy.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/DateTime.hpp>
#include <core/system/System.hpp>
#include <shared_core/SafeConvert.hpp>

#include <boost/date_time/posix_time/posix_time.hpp>

using namespace rstudio::core;

namespace rstudio::server::session::project_storage {

Result<storage::ProjectMetadata> parseNewProjectRequestParams(json::JsonRpcRequest& rpcRequest)
{
   storage::ProjectMetadata params;

   if (rpcRequest.kwparams.getSize() == 0)
   {
      const auto error = systemError(boost::system::errc::invalid_argument,
                          "No parameters provided", ERROR_LOCATION);
      return Unexpected(error);
   }

   // Required fields: path, name, launch_parameters
   if (!rpcRequest.kwparams.hasMember(kSessionProjectStoragePathField))
   {
      const auto error = systemError(boost::system::errc::invalid_argument,
                          "Missing required field: path", ERROR_LOCATION);
      return Unexpected(error);
   }
   if (!rpcRequest.kwparams[kSessionProjectStoragePathField].isString())
   {
      const auto error = systemError(boost::system::errc::invalid_argument,
                          "Invalid path: must be string", ERROR_LOCATION);
      return Unexpected(error);
   }
   params.displayPath = params.canonicalPath = rpcRequest.kwparams[kSessionProjectStoragePathField].getString();
   
   if (!rpcRequest.kwparams.hasMember(kSessionProjectStorageNameField))
   {
      const auto error = systemError(boost::system::errc::invalid_argument,
                          "Missing required field: name", ERROR_LOCATION);
      return Unexpected(error);
   }
   if (!rpcRequest.kwparams[kSessionProjectStorageNameField].isString())
   {
      const auto error = systemError(boost::system::errc::invalid_argument,
                          "Invalid name: must be string", ERROR_LOCATION);
      return Unexpected(error);
   }
   params.name = rpcRequest.kwparams[kSessionProjectStorageNameField].getString();

   if (!rpcRequest.kwparams.hasMember(kSessionProjectStorageLaunchParametersField))
   {
      const auto error = systemError(boost::system::errc::invalid_argument,
                          "Missing required field: launch_parameters", ERROR_LOCATION);
      return Unexpected(error);
   }
   if (!rpcRequest.kwparams[kSessionProjectStorageLaunchParametersField].isObject())
   {
      const auto error = systemError(boost::system::errc::invalid_argument,
                          "Invalid launch_parameters: must be object", ERROR_LOCATION);
      return Unexpected(error);
   }
   params.launchParams = rpcRequest.kwparams[kSessionProjectStorageLaunchParametersField].getObject();

   // Extract optional fields with defaults
   if (rpcRequest.kwparams.hasMember(kSessionProjectStorageProjectIdField))
   {
      if (!rpcRequest.kwparams[kSessionProjectStorageProjectIdField].isString())
      {
         const auto error = systemError(boost::system::errc::invalid_argument,
                           "Invalid project_id: must be string or empty", ERROR_LOCATION);
         return Unexpected(error);
      }
      params.projectId = rpcRequest.kwparams[kSessionProjectStorageProjectIdField].getString();
   }

   if (rpcRequest.kwparams.hasMember(kSessionProjectStorageDisplayNameField))
   {
      if (rpcRequest.kwparams[kSessionProjectStorageDisplayNameField].isString())
         params.displayName = rpcRequest.kwparams[kSessionProjectStorageDisplayNameField].getString();
   }
   params.displayName = params.displayName.empty() ? params.name : params.displayName;

   if (rpcRequest.kwparams.hasMember(kSessionProjectStorageRVersionField))
   {
      if (rpcRequest.kwparams[kSessionProjectStorageRVersionField].isString())
         params.lastRVersion = rpcRequest.kwparams[kSessionProjectStorageRVersionField].getString();
   }

   if (rpcRequest.kwparams.hasMember(kSessionProjectStoragePythonVersionField))
   {
      if (rpcRequest.kwparams[kSessionProjectStoragePythonVersionField].isString())
         params.lastPythonVersion = rpcRequest.kwparams[kSessionProjectStoragePythonVersionField].getString();
   }

   params.lastEditor = "RStudio";
   if (rpcRequest.kwparams.hasMember(kSessionProjectStorageEditorField))
   {
      if (rpcRequest.kwparams[kSessionProjectStorageEditorField].isString())
         params.lastEditor = rpcRequest.kwparams[kSessionProjectStorageEditorField].getString();
   }

   // `Editors` is editors that have been used with this project. Defaults to `lastEditor` when empty
   if (rpcRequest.kwparams.hasMember(kSessionProjectStorageEditorsField))
   {
      if (rpcRequest.kwparams[kSessionProjectStorageEditorsField].isArray())
         params.editors = rpcRequest.kwparams[kSessionProjectStorageEditorsField].getArray();
      else
         params.editors.push_back(json::Value(params.lastEditor));
   }
   else
   {
      params.editors.push_back(json::Value(params.lastEditor));
   }

   return params;
}

Result<storage::ProjectMetadataUpdate> parseUpdateProjectRequestParams(json::JsonRpcRequest& rpcRequest)
{
   storage::ProjectMetadataUpdate params;

   if (rpcRequest.kwparams.getSize() == 0)
   {
      const auto error = systemError(boost::system::errc::invalid_argument,
                          "No parameters provided", ERROR_LOCATION);
      return Unexpected(error);
   }

   // Extract required project_id 
   if (!rpcRequest.kwparams.hasMember(kSessionProjectStorageProjectIdField))
   {
      const auto error = systemError(boost::system::errc::invalid_argument,
                          "Missing required field: project_id", ERROR_LOCATION);
      return Unexpected(error);
   }
   if (!rpcRequest.kwparams[kSessionProjectStorageProjectIdField].isString())
   {
      const auto error = systemError(boost::system::errc::invalid_argument,
                          "Invalid project_id: must be string", ERROR_LOCATION);
      return Unexpected(error);
   }
   params.projectId = rpcRequest.kwparams[kSessionProjectStorageProjectIdField].getString();

   // Extract optional fields
   if (rpcRequest.kwparams.hasMember(kSessionProjectStoragePathField))
   {
      if (rpcRequest.kwparams[kSessionProjectStoragePathField].isString())
         params.displayPath = params.canonicalPath = rpcRequest.kwparams[kSessionProjectStoragePathField].getString();
   }

   if (rpcRequest.kwparams.hasMember(kSessionProjectStorageNameField))
   {
      if (rpcRequest.kwparams[kSessionProjectStorageNameField].isString())
         params.name = rpcRequest.kwparams[kSessionProjectStorageNameField].getString();
   }

   if (rpcRequest.kwparams.hasMember(kSessionProjectStorageDisplayNameField))
   {
      if (rpcRequest.kwparams[kSessionProjectStorageDisplayNameField].isString())
         params.displayName = rpcRequest.kwparams[kSessionProjectStorageDisplayNameField].getString();
   }

   if (rpcRequest.kwparams.hasMember(kSessionProjectStorageEditorField))
   {
      if (rpcRequest.kwparams[kSessionProjectStorageEditorField].isString())
         params.lastEditor = rpcRequest.kwparams[kSessionProjectStorageEditorField].getString();
   }

   if (rpcRequest.kwparams.hasMember(kSessionProjectStorageEditorsField))
   {
      if (rpcRequest.kwparams[kSessionProjectStorageEditorsField].isArray())
         params.editors = rpcRequest.kwparams[kSessionProjectStorageEditorsField].getArray();
   }

   if (rpcRequest.kwparams.hasMember(kSessionProjectStorageRVersionField))
   {
      if (rpcRequest.kwparams[kSessionProjectStorageRVersionField].isString())
         params.lastRVersion = rpcRequest.kwparams[kSessionProjectStorageRVersionField].getString();
   }

   if (rpcRequest.kwparams.hasMember(kSessionProjectStoragePythonVersionField))
   {
      if (rpcRequest.kwparams[kSessionProjectStoragePythonVersionField].isString())
         params.lastPythonVersion = rpcRequest.kwparams[kSessionProjectStoragePythonVersionField].getString();
   }

   return params;
}

Result<bool> userHasAccessToProjectId(const std::string& projectId,
                                      const std::string& username)
{
   std::vector<storage::ProjectMetadata> projects;
   Error error = storage::getProjectMetadata(username, &projects);
   if (error)
      return Unexpected(error);

   for (const auto& project : projects)
   {
      if (project.projectId == projectId)
      {
         return true;
      }
   }

   return false;
}

void handleNewProjectRpc(const std::string& username,
                         const http::Request& request,
                         http::Response* pResponse)
{
   const std::string& body = request.body();
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse new project RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   const auto paramsResult = parseNewProjectRequestParams(rpcRequest);
   if (!paramsResult)
   {
      error = paramsResult.error();
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }
   storage::ProjectMetadata params = paramsResult.value();

   // Populate fields that aren't provided by the request params
   params.ownerId = 0;  // Will be set to the user's licensed_users FK by insertProjectMetadata
   params.userId = 0;
   params.isClosed = false;
   params.lastSessionId = "";
   params.created = boost::posix_time::second_clock::universal_time();
   params.lastUsed = boost::posix_time::not_a_date_time;
   params.shareTime = boost::posix_time::not_a_date_time; 

   auto idResult = storage::allocateProjectId(params.projectId);
   if (!idResult)
   {
      error = idResult.error();
      error.addProperty("user", username);
      error.addOrUpdateProperty("description", "Internal server error");
      json::setJsonRpcError(error, pResponse, false);
      LOG_ERROR(error);
      return;
   }
   params.projectId = idResult.value();

   error = storage::insertProjectMetadata(params, username);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("project_id", params.projectId);
      error.addOrUpdateProperty("description", "Failed to insert project metadata");
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   json::JsonRpcResponse response;
   json::Object result;
   result["project_id"] = params.projectId;
   result["operation"] = "create";
   response.setResult(result);
   json::setJsonRpcResponse(response, pResponse);
}

void handleUpdateProjectRpc(const std::string& username,
                            const http::Request& request,
                            http::Response* pResponse)
{
   const std::string& body = request.body();
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse update project RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   const auto paramsResult = parseUpdateProjectRequestParams(rpcRequest);
   if (!paramsResult)
   {
      error = paramsResult.error();
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }
   storage::ProjectMetadataUpdate params = paramsResult.value();

   auto updateResult = storage::updateProjectMetadata(params, username);
   if (!updateResult)
   {
      error = updateResult.error();
      error.addProperty("user", username);
      error.addOrUpdateProperty("description", "Failed to update project metadata");
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   int rowsAffected = updateResult.value();
   if (rowsAffected > 0)
   {
      json::JsonRpcResponse response;
      json::Object result;
      result[kSessionProjectStorageUsernameField] = username;
      result[kSessionProjectStorageProjectIdField] = params.projectId;
      result["operation"] = "update";
      if (params.displayPath.has_value()) result[kSessionProjectStoragePathField] = params.displayPath.value();
      if (params.name.has_value()) result[kSessionProjectStorageNameField] = params.name.value();
      if (params.displayName.has_value()) result[kSessionProjectStorageDisplayNameField] = params.displayName.value();
      if (params.lastEditor.has_value()) result[kSessionProjectStorageEditorField] = params.lastEditor.value();
      if (params.editors.has_value()) result[kSessionProjectStorageEditorsField] = params.editors.value();
      if (params.lastRVersion.has_value()) result[kSessionProjectStorageRVersionField] = params.lastRVersion.value();
      if (params.lastPythonVersion.has_value()) result[kSessionProjectStoragePythonVersionField] = params.lastPythonVersion.value();
      response.setResult(result);
      json::setJsonRpcResponse(response, pResponse);

      return;
   }

   // project doesn't exist. Check if we got enough metadata to be able to create a new project
   LOG_DEBUG_MESSAGE("No existing project found with project_id " + params.projectId + " for user " + username + ". Attempting to create new project instead.");
   handleNewProjectRpc(username, request, pResponse);
}


Error initialize()
{
   auto newProjectHandler = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleNewProjectRpc(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };

   auto updateProjectHandler = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleUpdateProjectRpc(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };

   if (options().sessionUseFileStorage())
   {
      session_rpc::addHttpProxyHandler(kSessionNewProjectStorageRpc, newProjectHandler);
      session_rpc::addHttpProxyHandler(kSessionUpdateProjectStorageRpc, updateProjectHandler);
   }

   return Success();
}

} // namespace rstudio::server::session::project_storage