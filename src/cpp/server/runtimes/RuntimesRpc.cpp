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
#include <core/StringUtils.hpp>
#include <core/system/System.hpp>
#include <core/system/Process.hpp>

#include <algorithm>

#include <server/ServerUriHandlers.hpp>
#include <server/session/ServerSessionRpc.hpp>
#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerOptionsOverlay.gen.hpp>
#include <server/auth/ServerAuthHandler.hpp>

#include <server_core/ServerDatabase.hpp>

#include "../ServerJobLauncherRpc.hpp"
#include "../ServerJobLauncher.hpp"

using namespace rstudio::core;
using namespace rstudio::server::job_launcher::rpc;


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

core::Error listRuntimes(const std::string& cluster,
                         const boost::optional<std::string>& resourceId,
                       json::Array* pResultJson)
{
   Result<std::vector<Runtime>> result;

   if (cluster.empty())
   {
      result = runtimeStore().listRuntimes();
   }
   else
   {
      result = runtimeStore().listRuntimes(cluster, resourceId);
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

core::Error deleteRuntimesByCluster(const std::string& cluster,
                                    const boost::optional<std::string>& resourceId,
                                    json::Object* pResultJson)
{
   if (cluster.empty())
      return Error(boost::system::errc::invalid_argument,
                   "Cluster name is required",
                   ERROR_LOCATION);

   Error error = runtimeStore().deleteRuntimes(cluster, resourceId);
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
const char* const kRuntimesInspectEndpoint = "/runtime_rpc/inspect_runtimes";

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

   // Send the array directly in the response without JSON-RPC wrapper
   pConnection->response().setNoCacheHeaders();
   pConnection->response().setContentType(json::kJsonContentType);
   pConnection->response().setBody(resultJson.write());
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

   std::string cluster;
   boost::optional<std::string> resourceId = boost::none;

   if (rpcRequest.params.getSize() > 0)
   {
      json::Object paramsObj;
      error = json::readParam(rpcRequest.params, 0, &paramsObj);
      if (!error)
      {
         json::readObject(paramsObj, "cluster", cluster);
         // Only set resourceId if the field exists in the parameters
         if (paramsObj.hasMember("resourceId"))
         {
            std::string resourceIdStr;
            json::readObject(paramsObj, "resourceId", resourceIdStr);
            resourceId = resourceIdStr;  // Set the optional to the value even if empty
         }
      }
   }

   json::Array resultJson;
   error = listRuntimes(cluster, resourceId, &resultJson);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   // Send the array directly in the response without JSON-RPC wrapper
   pConnection->response().setNoCacheHeaders();
   pConnection->response().setContentType(json::kJsonContentType);
   pConnection->response().setBody(resultJson.write());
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
   if (paramsObj.hasMember("runtimeId"))
   {
      std::string runtimeIdStr;
      error = json::readObject(paramsObj, "runtimeId", runtimeIdStr);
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
      std::string cluster;
      boost::optional<std::string> resourceId = boost::none;
      error = json::readObject(paramsObj, "cluster", cluster);
      if (error)
      {
         LOG_ERROR(error);
         json::setJsonRpcError(error, &(pConnection->response()));
         pConnection->writeResponse();
         return;  
      }

      // Only set resourceId if the field exists in the parameters
      if (paramsObj.hasMember("resourceId"))
      {
         std::string resourceIdStr;
         json::readObject(paramsObj, "resourceId", resourceIdStr);
         resourceId = resourceIdStr;
      }

      error = deleteRuntimesByCluster(cluster, resourceId, &resultJson);
   }

   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   // Send the array directly in the response without JSON-RPC wrapper
   pConnection->response().setNoCacheHeaders();
   pConnection->response().setContentType(json::kJsonContentType);
   pConnection->response().setBody(resultJson.write());
   pConnection->writeResponse();
}

void handleInspectRuntimes(const std::string& username,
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

   json::Object paramsObj;
   error = json::readParam(rpcRequest.params, 0, &paramsObj);
   if (error) {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   // unpack parameters
   std::string cluster;
   std::string jobUser;
   std::vector<std::string> pythonPaths;
   std::vector<std::string> rPaths;
   std::vector<std::string> inspectionLanguages;
   boost::optional<std::string> image = boost::none;
   boost::optional<std::string> queue = boost::none;
   boost::optional<int> verbosity = boost::none;
   boost::optional<std::string> maybeRpcPythonPaths = boost::none;
   boost::optional<std::string> maybeRpcRPaths = boost::none;
   boost::optional<std::string> maybeRpcLanguages = boost::none;

   error = json::readObject(paramsObj,
       "cluster", cluster,
       "image", image,
       "queue", queue,
       "verbosity", verbosity,
       "pythonPaths", maybeRpcPythonPaths,
       "rPaths", maybeRpcRPaths,
       "languages", maybeRpcLanguages,
       "user", jobUser);
       
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   // Validate that user is provided
   if (jobUser.empty())
   {
      Error error = Error(json::errc::ParamMissing,
                         "User parameter is required for inspection",
                         ERROR_LOCATION);
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   // Validate that user exists in the licensed_users table
   Result<int> userIdResult = server::auth::handler::getUserId(jobUser);
   if (!userIdResult)
   {
      Error validationError = userIdResult.error();
      LOG_ERROR(validationError);
      json::setJsonRpcError(validationError, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   // Use RPC pythonPaths if provided, otherwise use server config
   if (maybeRpcPythonPaths)
   {
      const std::string& rpcPythonPaths = maybeRpcPythonPaths.value();
      boost::split(pythonPaths, rpcPythonPaths, boost::is_any_of(","));
      for (std::string& path : pythonPaths)
      {
         boost::algorithm::trim(path);
      }
      // Remove empty strings
      pythonPaths.erase(std::remove_if(pythonPaths.begin(), pythonPaths.end(),
                                        [](const std::string& s) { return s.empty(); }),
                        pythonPaths.end());
   }
   else
   {
      pythonPaths = getServerStringsOption(kInspectionPythonPaths);
   }

   // Use RPC rPaths if provided, otherwise use server config
   if (maybeRpcRPaths)
   {
      const std::string& rpcRPaths = maybeRpcRPaths.value();
      boost::split(rPaths, rpcRPaths, boost::is_any_of(","));
      for (std::string& path : rPaths)
      {
         boost::algorithm::trim(path);
      }
      // Remove empty strings
      rPaths.erase(std::remove_if(rPaths.begin(), rPaths.end(),
                                   [](const std::string& s) { return s.empty(); }),
                   rPaths.end());
   }
   else
   {
      rPaths = getServerStringsOption(kInspectionRPaths);
   }

   // Use RPC languages if provided, otherwise use server config
   if (maybeRpcLanguages)
   {
      const std::string& rpcLanguages = maybeRpcLanguages.value();
      boost::split(inspectionLanguages, rpcLanguages, boost::is_any_of(","));
      for (std::string& lang : inspectionLanguages)
      {
         boost::algorithm::trim(lang);
      }
      // Remove empty strings
      inspectionLanguages.erase(std::remove_if(inspectionLanguages.begin(), inspectionLanguages.end(),
                                                [](const std::string& s) { return s.empty(); }),
                                 inspectionLanguages.end());
   }
   else
   {
      inspectionLanguages = getServerStringsOption(kInspectionLanguages);
   }

   // Validate cluster is not empty
   if (cluster.empty())
   {
      error = Error(boost::system::errc::invalid_argument,
                    "Cluster name is required",
                    ERROR_LOCATION);
      LOG_ERROR(error);
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   // Validate cluster exists and check its properties
   job_launcher::launcherClient()->getCluster(
      cluster,
      username,
      [=](const json::Object& clusterInfo)
      {
         // Extract cluster properties
         std::string clusterType;
         json::Array queues;
         bool supportsContainers = false;
         std::string defaultQueue;

         Error error = json::getOptionalParam(clusterInfo, "type", std::string(), &clusterType);
         if (error)
         {
            LOG_ERROR(error);
            json::setJsonRpcError(error, &(pConnection->response()));
            pConnection->writeResponse();
            return;
         }
         
         // Validate queue is provided for slurm clusters
         if (!queue && clusterType == "slurm")
         {
            
            error = Error(boost::system::errc::invalid_argument,
                        "Queue is required for slurm cluster '" + cluster + "'",
                        ERROR_LOCATION);
            LOG_ERROR(error);
            json::setJsonRpcError(error, &(pConnection->response()));
            pConnection->writeResponse();
            return;
         }

         // Validate image is provided for kubernetes clusters
         if (!image && clusterType == "kubernetes")
         {
            error = Error(boost::system::errc::invalid_argument,
                        "Image is required for kubernetes cluster '" + cluster + "'",
                        ERROR_LOCATION);
            LOG_ERROR(error);
            json::setJsonRpcError(error, &(pConnection->response()));
            pConnection->writeResponse();
            return;
         }

         // Check if the specified queue exists in the cluster's queue list
         error = json::getOptionalParam(clusterInfo, "queues", json::Array(), &queues);
         if (error)
         {
            LOG_ERROR(error);
            json::setJsonRpcError(error, &(pConnection->response()));
            pConnection->writeResponse();
            return;
         }

         if (queue)
         {
            bool queueFound = false;
            for (const json::Value& queueValue : queues)
            {
               if (queueValue.isString() && queueValue.getString() == queue.value())
               {
                  queueFound = true;
                  break;
               }
            }

            if (!queueFound)
            {
               error = Error(boost::system::errc::invalid_argument,
                           "Queue '" + queue.value() + "' not found in cluster '" + cluster + "'",
                           ERROR_LOCATION);
               LOG_ERROR(error);
               json::setJsonRpcError(error, &(pConnection->response()));
               pConnection->writeResponse();
               return;
            }
         }

         // Validate container image parameter
         error = json::getOptionalParam(clusterInfo, "supportsContainers", false, &supportsContainers);
         if (error)
         {
            LOG_ERROR(error);
            json::setJsonRpcError(error, &(pConnection->response()));
            pConnection->writeResponse();
            return;
         }
         
         if (image && !supportsContainers)
         {
            error = Error(boost::system::errc::invalid_argument,
                        "Cluster '" + cluster + "' does not support containers",
                        ERROR_LOCATION);
            LOG_ERROR(error);
            json::setJsonRpcError(error, &(pConnection->response()));
            pConnection->writeResponse();
            return;
         }

         // Validation passed, proceed with job creation and submission
         // Create a new job
         json::Object jobJson;
         jobJson["exe"] = "/usr/lib/rstudio-server/bin/pwb-inspector";
         json::Array argsJson;
         argsJson.push_back("inspect");

         if (inspectionLanguages.size() > 0)
         {
            argsJson.push_back("--languages");
            argsJson.push_back(boost::algorithm::join(inspectionLanguages, ","));
         }

         if (rPaths.size() > 0)
         {
            argsJson.push_back("--r-paths");
            argsJson.push_back(boost::algorithm::join(rPaths, ","));
         }

         if (pythonPaths.size() > 0)
         {
            argsJson.push_back("--python-paths");
            argsJson.push_back(boost::algorithm::join(pythonPaths, ","));
         }

         if (verbosity)
         {
            argsJson.push_back("--verbose");
            argsJson.push_back(std::to_string(*verbosity));
         }

         jobJson["args"] = argsJson;
         jobJson["cluster"] = cluster;

         boost::optional<std::string> resourceId = boost::none;
         if (image) {
            json::Object containerObj;
            containerObj["image"] = image.value();
            jobJson["container"] = containerObj;
            resourceId = image.value();
         }
         else if (queue) {
            json::Array queuesArray;
            queuesArray.push_back(queue.value());
            jobJson["queues"] = queuesArray;
            resourceId = queue.value();
         }

         jobJson["name"] = "Workbench Inspection";
         jobJson["user"] = jobUser;
         json::Array tags;
         tags.push_back("pwb-inspection:true");
         tags.push_back("pwb-needs-components");
         jobJson["tags"] = tags;

         LOG_DEBUG_MESSAGE("Submitting workbench inspection job for user " + jobUser + ": " + jobJson.write());

         rstudio::server::job_launcher::rpc::submitInspectionJob(jobUser, pConnection, jobJson, cluster, resourceId);
      },
      [=](const core::Error& error)
      {
         LOG_ERROR(error);
         json::setJsonRpcError(error, &(pConnection->response()));
         pConnection->writeResponse();
      });
}

} // anonymous namespace

core::Error initialize()
{
   // Register the RPC handlers
   session_rpc::addHttpProxyHandler(kRuntimesAddEndpoint, handleAddRuntimes);
   session_rpc::addHttpProxyHandler(kRuntimesListEndpoint, handleListRuntimes);
   session_rpc::addHttpProxyHandler(kRuntimesDeleteEndpoint, handleDeleteRuntimes);
   session_rpc::addHttpProxyHandler(kRuntimesInspectEndpoint, handleInspectRuntimes);
   LOG_DEBUG_MESSAGE("Runtime RPC handlers registered");

   return Success();
}

} // namespace runtimes
} // namespace server
} // namespace rstudio
