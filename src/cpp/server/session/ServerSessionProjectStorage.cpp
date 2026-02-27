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

namespace {
Error operator||(const Error& lhs, const Error& rhs)
{
   if (!lhs) {
      return lhs;
   }
   return rhs;
}
} // anonymous namespace

Result<storage::ProjectMetadataUpdate> parseProjectMetadataRequestParams(json::JsonRpcRequest& rpcRequest)
{
   storage::ProjectMetadataUpdate params;

   json::Object fields;

   // get required kwparams
   Error error = json::readObject(rpcRequest.kwparams, kSessionProjectStorageProjectIdField, params.projectId) ||
      json::readObject(rpcRequest.kwparams, kSessionProjectStorageFieldsField, fields);
   if (error)
      return Unexpected(error);

   // get optional fields
   boost::optional<std::string> lastUsed;
   error = json::readObject(fields, kSessionProjectStoragePathField, params.canonicalPath) ||
      json::readObject(fields, kSessionProjectStorageNameField, params.name) ||
      json::readObject(fields, kSessionProjectStorageProjectIdField, params.projectId) ||
      json::readObject(fields, kSessionProjectStorageRVersionField, params.lastRVersion) ||
      json::readObject(fields, kSessionProjectStoragePythonVersionField, params.lastPythonVersion) ||
      json::readObject(fields, kSessionProjectStorageLaunchParametersField, params.launchParams) ||
      json::readObject(fields, kSessionProjectStorageDisplayNameField, params.displayName) ||
      json::readObject(fields, kSessionProjectStorageLastSessionIdField, params.lastSessionId) ||
      json::readObject(fields, kSessionProjectStorageEditorField, params.lastEditor) ||
      json::readObject(fields, kSessionProjectStorageEditorsField, params.editors) ||
      json::readObject(fields, kSessionProjectStorageIsClosedField, params.isClosed) ||
      json::readObject(fields, kSessionProjectStorageLastUsedField, lastUsed);
   if (error)
      return Unexpected(error);

   if (lastUsed.has_value())
   {
      boost::posix_time::ptime lastUsedTime;
      bool ok = date_time::parseUtcTimeFromZoneString(lastUsed.value(), &lastUsedTime);
      if (ok)
         params.lastUsed = lastUsedTime;
   }

   return params;
}

void handleProjectMetadataRpc(const std::string& username,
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

   const auto paramsResult = parseProjectMetadataRequestParams(rpcRequest);
   if (!paramsResult)
   {
      error = paramsResult.error();
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }
   storage::ProjectMetadataUpdate params = paramsResult.value();

   error = storage::upsertProjectMetadata(params, username);
   if (error)
   {
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      if (!error.getProperty("conflict").empty())
      {
         pResponse->setStatusCode(http::status::Conflict);
      }
      LOG_ERROR(error);
      return;
   }

   json::JsonRpcResponse response;
   json::Object result;
   result["ok"] = true;
   response.setResult(result);
   json::setJsonRpcResponse(response, pResponse);
}


Error initialize()
{
   auto projectMetadataHandler = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleProjectMetadataRpc(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };

   if (!options().sessionUseFileStorage())
   {
      session_rpc::addHttpProxyHandler(kSessionProjectStorageRpc, projectMetadataHandler);
   }

   return Success();
}

} // namespace rstudio::server::session::project_storage
