/*
 * SessionDatabricks.cpp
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

#include "SessionDatabricks.hpp"
#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionModuleContext.hpp>
#include "../connections/Connection.hpp"
#include "../connections/SessionConnections.hpp"

#include <shared_core/Error.hpp>
#include <shared_core/json/Json.hpp>

#include <core/Exec.hpp>
#include <core/json/JsonRpc.hpp>

#include <r/RExec.hpp>
#include <r/RSexp.hpp>
#include <r/RJson.hpp>

#include "session-config.h"

using namespace rstudio::core;
using namespace rstudio::session::modules::connections;
namespace rstudio {
namespace session {
namespace modules {
namespace databricks {

bool s_databricksEnabled = false;

void onSessionInfo(json::Object* pSessionInfo)
{
   json::Object& sessionInfo = *pSessionInfo;
   sessionInfo["databricks_enabled"] = s_databricksEnabled;
}

core::Error databricksGetRpc(const core::json::JsonRpcRequest& request, core::json::JsonRpcResponse* pResponse)
{
   core::json::Object jsonResult;
   std::string apiPath, apiType, params;
   core::Error error = core::json::readParams(
            request.params,
            &apiPath,
            &apiType,
            &params
   );
   if (error)
   {
      return error;
   }

   // Identify to Databricks that requests are coming from Workbench.
   // Set the user agent env var if it is not already set.
   if (system::getenv("SPARK_CONNECT_USER_AGENT").empty())
   {
      system::setenv("SPARK_CONNECT_USER_AGENT", "posit-workbench-rstudio/" RSTUDIO_VERSION);
   }

   SEXP result;
   r::sexp::Protect protect;
   error = r::exec::RFunction(".rs.performDatabricksRequest")
            .addParam(apiPath)
            .addParam(apiType)
            .addParam(params)
            .call(&result, &protect);
   std::string databricksResult = r::sexp::asString(result);
   LOG_DEBUG_MESSAGE(databricksResult);
   jsonResult["response"] = databricksResult;
   pResponse->setResult(jsonResult);
   return core::Success();
}

Error databricksGetClusterIds(std::set<std::string>* pClusterIds) {
   json::JsonRpcRequest databricksReq;
   databricksReq.method = "databricks_request";
   databricksReq.params.push_back(json::Value("api/2.0/clusters/list"));
   databricksReq.params.push_back(json::Value("GET"));
   databricksReq.params.push_back(json::Value("{}"));

   json::JsonRpcResponse databricksRes;
   Error error = databricksGetRpc(databricksReq, &databricksRes);
   if (error)
      return error;

   if (!databricksRes.result().isObject())
      return Error(json::errc::ParseError, "Databricks response is not an object.", ERROR_LOCATION);

   std::string databricksResString;
   error = json::readObject(databricksRes.result().getObject(), "response", databricksResString);
   if (error)
      return error;

   json::Object databricksObj;
   error = databricksObj.parse(databricksResString);
   if (error)
      return error;

   json::Array clustersArr;
   error = json::readObject(databricksObj, "clusters", clustersArr);
   if (error)
      return error;

   for (auto&& cluster : clustersArr)
   {
      if (!cluster.isObject())
      {
         LOG_DEBUG_MESSAGE("Cluster is not an object. Skipping.");
         continue;
      }
      std::string clusterId;
      error = json::readObject(cluster.getObject(), "cluster_id", clusterId);
      pClusterIds->insert(clusterId);
   }
   return Success();
}

Error databricksGetConnections(const json::JsonRpcRequest& request, json::JsonRpcResponse* pResponse) {
   std::string activeConnectionsOnly;
   Error error = json::readParams(request.params, &activeConnectionsOnly);
   if (error)
      return error;

   // Retrieve the list of Databricks cluster ids
   std::set<std::string> clusterIds;
   error = databricksGetClusterIds(&clusterIds);
   if (error)
      return error;

   // Check if we are only returning active connections
   const bool activeOnly = activeConnectionsOnly == "true";
   json::Array activeConnectionsJson;
   if (activeOnly)
      activeConnectionsJson = activeConnectionsAsJson();

   // Filter out non-databricks connections and connections that are not active (if applicable)
   json::Array connectionsJson = connectionsAsJson();
   json::Array connectionsJsonFiltered;
   for (auto&& connectionJson : connectionsJson)
   {
      if (!connectionJson.isObject())
      {
         LOG_DEBUG_MESSAGE("Connection is not an object. Skipping.");
         continue;
      }

      Connection connection;
      const json::Object& connectionObj = connectionJson.getObject();
      error = connectionFromJson(connectionObj, &connection);
      if (error)
         continue;

      // Skip non-databricks connections
      if (connection.clusterId.empty() || clusterIds.find(connection.clusterId) == clusterIds.end())
         continue;

      // Skip non-active connections if applicable
      if (activeOnly)
      {
         bool hasActiveConnection = false;
         for (auto&& activeConnectionIdJson : activeConnectionsJson)
         {
            if (!activeConnectionIdJson.isObject())
            {
               LOG_DEBUG_MESSAGE("Connection Id is not an object. Skipping.");
               continue;
            }
            ConnectionId connectionId;
            const json::Object& activeConnectionObj = activeConnectionIdJson.getObject();
            error = connectionIdFromJson(activeConnectionObj, &connectionId);
            if (error)
               continue;

            if (hasConnectionId(connectionId, connectionObj))
            {
               hasActiveConnection = true;
               break;
            }
         }
         if (!hasActiveConnection)
            continue;
      }

      connectionsJsonFiltered.push_back(connectionObj);
   }

   if (connectionsJsonFiltered.getSize() == 0)
   {
      LOG_DEBUG_MESSAGE("No Databricks connections found.");
   }

   pResponse->setResult(connectionsJsonFiltered);
   return Success();
}

bool databricksEnabled()
{
   return s_databricksEnabled;
}

core::Error initialize()
{
   s_databricksEnabled = session::options().getBoolOverlayOption(kDatabricksEnabled);

   using namespace module_context;
   events().onSessionInfo.connect(onSessionInfo);

   // register rpc functions
   core::ExecBlock initBlock;
   initBlock.addFunctions()
     (boost::bind(module_context::registerRpcMethod, "databricks_request", databricksGetRpc))
     (boost::bind(module_context::registerRpcMethod, "databricks_get_connections", databricksGetConnections))
     (boost::bind(module_context::sourceModuleRFile, "SessionDatabricks.R"))
   ;
   return initBlock.execute();
}

} // namespace databricks
} // namespace modules
} // namespace session
} // namespace rstudio