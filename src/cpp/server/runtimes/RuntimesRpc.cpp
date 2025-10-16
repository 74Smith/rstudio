/*
 * RuntimesRpc.cpp
 *
 * Copyright (C) 2025 by Posit, PBC
 *
 * Unless you have received this program directly from Posit pursuant
 * to the terms of a commercial license agreement with Posit, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "RuntimesRpc.hpp"
#include "RuntimeJson.hpp"
#include "Runtime.hpp"
#include "RuntimeStore.hpp"
#include <server_core/ServerDatabase.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/AsyncConnection.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/session/ServerSessionRpc.hpp>
#include <server_core/ServerDatabase.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace runtimes {

RuntimeStore& runtimeStore()
{
   static const auto getConnection = []()
   { return server_core::database::getConnection(); };
   static boost::shared_ptr<RuntimeStore> store = createRuntimeStore(getConnection);
   return *store;
}

core::Error addRuntimes(const std::string& runtimesJsonStr,
                       json::Array* pResultJson)
{
   json::Value jsonValue;
   Error error = jsonValue.parse(runtimesJsonStr);
   if (error)
      return error;

   std::vector<RuntimeCreate> runtimeCreates;

   if (json::isType<json::Array>(jsonValue))
   {
      json::Array jsonArray = jsonValue.getArray();

      if (jsonArray.getSize() == 0)
         return Error(boost::system::errc::invalid_argument,
                     "Runtime specifications array is empty",
                     ERROR_LOCATION);

      for (const json::Value& runtimeValue : jsonArray)
      {
         if (!json::isType<json::Object>(runtimeValue))
            return Error(boost::system::errc::invalid_argument,
                        "Array element is not a valid runtime object",
                        ERROR_LOCATION);

         json::Object runtimeObj = runtimeValue.getObject();
         RuntimeCreate runtimeCreate;
         error = jsonToRuntimeCreate(runtimeObj, runtimeCreate);
         if (error)
            return error;

         runtimeCreates.push_back(runtimeCreate);
      }
   }
   else if (json::isType<json::Object>(jsonValue))
   {
      json::Object jsonObj = jsonValue.getObject();
      RuntimeCreate runtimeCreate;
      error = jsonToRuntimeCreate(jsonObj, runtimeCreate);
      if (error)
         return error;

      runtimeCreates.push_back(runtimeCreate);
   }
   else
   {
      return Error(boost::system::errc::invalid_argument,
                  "Runtime specification must be an object or array of objects",
                  ERROR_LOCATION);
   }

   Result<std::vector<Runtime>> result = runtimeStore().createRuntimes(runtimeCreates);
   if (!result)
      return result.error();

   core::Result<core::json::Array> runtimesArray = runtimeListToJson(result.value());
   if (!runtimesArray)
      return runtimesArray.error();

   *pResultJson = runtimesArray.value();

   return Success();
}

core::Error listRuntimes(const std::string& clusterName,
                         const boost::optional<std::string>& resourceId,
                       json::Array* pResultJson)
{
   Result<std::vector<Runtime>> result;

   if (clusterName.empty())
   {
      result = runtimeStore().listRuntimes();
   }
   else
   {
      result = runtimeStore().listRuntimes(clusterName, resourceId);
   }

   if (!result)
      return result.error();

   core::Result<json::Array> maybeRuntimeList = runtimeListToJson(result.value());
   if (!maybeRuntimeList)
      return maybeRuntimeList.error();
      
   *pResultJson = maybeRuntimeList.value();
   return Success();
}

core::Error deleteRuntimeById(const std::string& runtimeId,
                              json::Object* pResultJson)
{
   if (runtimeId.empty())
      return Error(boost::system::errc::invalid_argument,
                   "Runtime ID cannot be empty",
                   ERROR_LOCATION);

   Error error = runtimeStore().deleteRuntime(runtimeId);
   if (error)
      return error;

   // Return a properly formatted JSON response
   json::Object resultObj;
   resultObj["success"] = true;
   *pResultJson = resultObj;

   return Success();
}

core::Error deleteRuntimesByCluster(const std::string& clusterName,
                                    const boost::optional<std::string>& resourceId,
                                    json::Object* pResultJson)
{
   if (clusterName.empty())
      return Error(boost::system::errc::invalid_argument,
                   "Cluster name is required",
                   ERROR_LOCATION);

   Error error = runtimeStore().deleteRuntimes(clusterName, resourceId);
   if (error)
      return error;

   json::Object resultObj;
   resultObj["success"] = true;
   *pResultJson = resultObj;

   return Success();
}

namespace {

// Constants for RPC endpoints
const char* const kRuntimesAddEndpoint = "/runtime_rpc/add_runtimes";
const char* const kRuntimesListEndpoint = "/runtime_rpc/list_runtimes";
const char* const kRuntimesDeleteEndpoint = "/runtime_rpc/delete_runtimes";

void handleAddRuntimes(const std::string& username,
                       boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest rpcRequest;
   const std::string& body = pConnection->request().body();
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   if (rpcRequest.params.getSize() < 1)
   {
      Error error = Error(json::errc::ParamMissing,
                      "No runtime JSON specification provided",
                      ERROR_LOCATION);
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   std::string runtimeJsonStr;
   error = json::readParams(rpcRequest.params, &runtimeJsonStr);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   json::Array resultJson;
   error = addRuntimes(runtimeJsonStr, &resultJson);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   json::JsonRpcResponse response;
   response.setResult(resultJson);
   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

void handleListRuntimes(const std::string& username,
                        boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest rpcRequest;
   const std::string& body = pConnection->request().body();
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   std::string clusterName;
   boost::optional<std::string> resourceId = boost::none;

   if (rpcRequest.params.getSize() > 0)
   {
      json::Object paramsObj;
      error = json::readParam(rpcRequest.params, 0, &paramsObj);
      if (!error)
      {
         json::readObject(paramsObj, "cluster_name", clusterName);

         // Only set resourceId if the field exists in the parameters
         if (paramsObj.hasMember("resource_id"))
         {
            std::string resourceIdStr;
            json::readObject(paramsObj, "resource_id", resourceIdStr);
            resourceId = resourceIdStr;  // Set the optional to the value even if empty
         }
      }
   }

   json::Array resultJson;
   error = listRuntimes(clusterName, resourceId, &resultJson);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   json::JsonRpcResponse response;
   response.setResult(resultJson);
   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}


void handleDeleteRuntimes(const std::string& username,
                          boost::shared_ptr<core::http::AsyncConnection> pConnection)
{

   json::JsonRpcRequest rpcRequest;
   const std::string& body = pConnection->request().body();
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   if (rpcRequest.params.getSize() < 1)
   {
      Error error = Error(json::errc::ParamMissing,
                      "No deletion parameters provided",
                      ERROR_LOCATION);
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   json::Object paramsObj;
   error = json::readParam(rpcRequest.params, 0, &paramsObj);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }


   json::Object resultJson;
   if (paramsObj.hasMember("runtime_id"))
   {
      std::string runtimeIdStr;
      error = json::readObject(paramsObj, "runtime_id", runtimeIdStr);
      if (error)
      {
         LOG_ERROR(error);
         json::setJsonRpcError(error, &(pConnection->response()));
         pConnection->writeResponse();
         return;
      }

      error = deleteRuntimeById(runtimeIdStr, &resultJson);
   }
   else
   {
      std::string clusterName;
      boost::optional<std::string> resourceId = boost::none;
      error = json::readObject(paramsObj, "cluster_name", clusterName);
      if (error)
      {
         LOG_ERROR(error);
         json::setJsonRpcError(error, &(pConnection->response()));
         pConnection->writeResponse();
         return;  
      }

      // Only set resourceId if the field exists in the parameters
      if (paramsObj.hasMember("resource_id"))
      {
         std::string resourceIdStr;
         json::readObject(paramsObj, "resource_id", resourceIdStr);
         resourceId = resourceIdStr;
      }

      error = deleteRuntimesByCluster(clusterName, resourceId, &resultJson);
   }

   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   json::JsonRpcResponse response;
   response.setResult(resultJson);
   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

} // anonymous namespace

core::Error initialize()
{
   // Register the RPC handlers
   session_rpc::addHttpProxyHandler(kRuntimesAddEndpoint, handleAddRuntimes);
   session_rpc::addHttpProxyHandler(kRuntimesListEndpoint, handleListRuntimes);
   session_rpc::addHttpProxyHandler(kRuntimesDeleteEndpoint, handleDeleteRuntimes);
   LOG_DEBUG_MESSAGE("Runtime RPC handlers registered");

   return Success();
}

} // namespace runtimes
} // namespace server
} // namespace rstudio