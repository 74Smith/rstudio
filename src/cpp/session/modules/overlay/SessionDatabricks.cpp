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
#include <session/SessionServerRpc.hpp>
#include "../connections/Connection.hpp"
#include "../connections/SessionConnections.hpp"

#include <shared_core/Error.hpp>
#include <shared_core/json/Json.hpp>

#include <core/Exec.hpp>
#include <core/FileSerializer.hpp>
#include <core/gatekeeper/GateFeatures.hpp>
#include <core/http/TcpIpBlockingClientSsl.hpp>
#include <core/http/URL.hpp>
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
bool s_licenseTierChecked = false; // Have we tried to check databricks against the license tier yet?

// User-agent for Databricks requests. For non-desktop this should be set by
// Workbench.
std::string s_useragent;

// The path to the Databricks configuration file where the access information
// is stored.
FilePath s_databricksConfigFile;

// The Databricks host for Workbench-managed credentials.
std::string s_databricksHost;

// The current OAuth2 access token from Workbench-managed credentials.
std::string s_token;
std::mutex s_mutex;

void onSessionInfo(json::Object* pSessionInfo)
{
   json::Object& sessionInfo = *pSessionInfo;
   sessionInfo["databricks_enabled"] = databricksEnabled();
   sessionInfo["databricks_instance"] = s_databricksHost;
   std::lock_guard<std::mutex> guard(s_mutex);
   sessionInfo["databricks_authenticated"] = !s_token.empty() && !s_databricksHost.empty();
}

std::string systemGetHostUrl()
{
   const std::string hostEnvVar = system::getenv("DATABRICKS_HOST");
   const boost::regex rmSchema("^https?:\\/\\/");
   const std::string host = boost::regex_replace(hostEnvVar, rmSchema, "");
   const core::http::URL hostUrl("https://" + host);
   return hostUrl.isValid() ? ("https://" + host) : host;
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

   const std::string host = systemGetHostUrl();
   std::string token;
   if (!host.empty() && host == s_databricksHost)
   {
      // The token value may be refreshed on another thread, so serialize access
      // to it here.
      std::lock_guard<std::mutex> guard(s_mutex);
      token = s_token;
   }

   if (token.empty())
   {
      token = system::getenv("DATABRICKS_TOKEN");
   }

   if (host.empty() || token.empty())
   {
      // If we somehow get here, don't attempt to make a broken HTTP request.
      LOG_DEBUG_MESSAGE("Can't make a Databricks API call with an empty "
                        "DATABRICKS_HOST and/or token");
      return core::Success();
   }

   if (boost::algorithm::starts_with(apiPath, "/"))
   {
      apiPath.erase(0, 1);
   }

   const std::string uri = boost::algorithm::ends_with(host, "/") ?
      host + apiPath : host + "/" + apiPath;
   core::http::URL url(uri);
   core::http::Request req;
   req.setHost(url.host());
   req.setUri(uri);
   req.setMethod(apiType);
   req.setHeader("Accept", "application/json");
   req.setHeader("Authorization", "Bearer " + token);
   req.setHeader("User-Agent", s_useragent);
   if (!params.empty())
   {
      req.setHeader("Content-Type", "application/json");
      req.setBody(params);
   }

   // Use the existing RPC debugging mechanism.
   const bool rpcDebug = !system::getenv("RSTUDIO_SESSION_RPC_DEBUG").empty();
   if (rpcDebug)
   {
      std::cerr << ">>>" << std::endl << req;
   }

   core::http::Response response;
   error = core::http::sendSslRequest(url.host(), "443", true, req, &response);
   if (error)
   {
      return error;
   }

   if (rpcDebug)
   {
      std::cerr << "<<<" << std::endl << response;
   }

   jsonResult["response"] = response.body();
   jsonResult["statusCode"] = response.statusCode();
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
      if (error) {
         LOG_DEBUG_MESSAGE("Cluster has a malformed cluster id. Skipping.");
         continue;
      }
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

Error databricksGetUsername(std::string *pUsername)
{
   json::JsonRpcRequest request;
   request.method = "databricks_request";
   request.params.push_back(json::Value("api/2.0/preview/scim/v2/Me"));
   request.params.push_back(json::Value("GET"));
   request.params.push_back(json::Value(""));

   json::JsonRpcResponse resp;
   Error error = databricksGetRpc(request, &resp);
   if (error)
      return error;

   if (!resp.result().isObject())
      return Error(json::errc::ParseError, "Empty response", ERROR_LOCATION);

   std::string body;
   error = json::readObject(resp.result().getObject(), "response", body);
   if (error)
      return error;

   json::Object response;
   error = response.parse(body);
   if (error)
      return error;

   std::string username;
   error = json::readObject(response, "userName", username);
   if (error)
      return error;

   *pUsername = username;
   return Success();
}

Error databricksGetAuthenticationState(const json::JsonRpcRequest& request, json::JsonRpcResponse* pResponse) {
   core::json::Object authenticationState;
   std::string token = system::getenv("DATABRICKS_TOKEN");
   std::string databricksHost = systemGetHostUrl();
   authenticationState["isOAuthConfigured"] = !s_databricksConfigFile.isEmpty();
   authenticationState["hasHost"] = !databricksHost.empty();
   authenticationState["hasToken"] = !token.empty();

   std::string username;
   if (!s_databricksConfigFile.isEmpty() || !token.empty())
   {
      // If we have credentials, look up the Databricks user who owns them.
      Error error = databricksGetUsername(&username);
      if (error)
      {
         error.addProperty("description",
                           "Failed to determine the user's Databricks username");
         LOG_ERROR(error);
      }
   }
   authenticationState["userName"] = username;

   pResponse->setResult(authenticationState);
   return Success();
}

Error databricksSetSelectedClusterId(const json::JsonRpcRequest& request, json::JsonRpcResponse* pResponse) {
   std::string clusterId;
   Error error = json::readParams(request.params, &clusterId);
   if (error)
      return error;

   // DATABRICKS_SELECTED_CLUSTER_ID is read by pysparklyr to determine the selected
   // cluster id to create a new connection for
   system::setenv("DATABRICKS_SELECTED_CLUSTER_ID", clusterId);

   return Success();
}

// only enable if we've also checked that databricks is supported by the license
bool databricksEnabled()
{
   return s_licenseTierChecked && s_databricksEnabled;
}

// Forward-declare this so it can be called recursively.
void refreshCredentialsAsync();

Error responseError(const json::Value& errorValue)
{
   if (!errorValue.isObject())
   {
      return Success();
   }

   json::Object err = json::Object(errorValue.getObject());
   int code = err["code"].getInt();
   if (code != json::errc::ExecutionError)
   {
      return systemError(boost::system::errc::protocol_error,
                         "JSON RPC error: " + err["message"].getString(),
                         ERROR_LOCATION);
   }

   // Execution errors have a nested error object.
   json::Object subErr = err["error"].getObject();

   // Probably a database error.
   return systemError(boost::system::errc::protocol_error,
                      "JSON RPC error: " + subErr["message"].getString(),
                      ERROR_LOCATION);
}

void handleOAuthTokenRpcResult(const FilePath& configFile,
                               const std::string& host,
                               const json::Value& rpcResult)
{
   json::JsonRpcResponse response;
   if (!json::JsonRpcResponse::parse(rpcResult, &response))
   {
      LOG_ERROR_MESSAGE("Malformed JSON RPC response.");
      return;
   }

   // Use the existing RPC debugging mechanism.
   if (!system::getenv("RSTUDIO_SESSION_RPC_DEBUG").empty())
   {
      std::cout << "<<<" << std::endl;
      response.getRawResponse().writeFormatted(std::cout);
      std::cout << std::endl;
   }

   Error error = responseError(response.error());
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   if (!response.result().getBool())
   {
      // No Databricks access token for this user.
      return;
   }

   std::string token;
   error = response.getField("access_token", &token);
   if (error)
   {
      error.addProperty("description", "Malformed JSON RPC response");
      LOG_ERROR(error);
      return;
   }

   // Update the in-memory token used by the Databricks pane for API requests.
   {
      std::lock_guard<std::mutex> guard(s_mutex);
      s_token = token;
   }

   // Write a Databricks configuration file of the form
   //
   // [workbench]
   // host = https://example.cloud.databricks.com
   // token = <access_token>
   const std::string config = "[workbench]\nhost = " + host + "\ntoken = " +
      token + "\n";

   error = writeStringToFile(configFile, config);
   if (error)
   {
      // Probably a unfixable filesystem error. Don't bother trying to refresh.
      LOG_ERROR(error);
      return;
   }

   // Opportunistically try to make the token file 0600.
   error = configFile.changeFileMode(FileMode::USER_READ_WRITE);
   if (error)
   {
      error.addProperty("path", configFile.getAbsolutePath());
      error.addProperty("description",
                        "Failed to change Databricks config file mode");
      LOG_ERROR(error);
   }

   // Tokens expire, so we need to refresh them periodically.
   //
   // TODO: Use the actual token expiry timestamp to schedule this more
   // intelligently.
   module_context::scheduleDelayedWork(boost::posix_time::minutes(5),
                                       refreshCredentialsAsync);
}

void refreshCredentialsAsync()
{
   if (s_databricksHost.empty() || s_databricksConfigFile.isEmpty())
   {
      LOG_DEBUG_MESSAGE("Can't refresh Databricks credentials with an empty "
                        "DATABRICKS_HOST or DATABRICKS_CONFIG_FILE");
      return;
   }

   const std::string method("/oauth_token");
   json::Array params;
   params.push_back(s_databricksHost + "/oidc");
   // The second param is scopes, but we don't need to specify any.
   // Workbench has special handling that determines the expected token scopes
   // for Databricks URLs.
   params.push_back("");
   json::JsonRpcRequest request;
   request.method = method;
   request.params = params;

   server_rpc::invokeServerRpcAsync(
      method, request.toJsonObject(),
      [=](const json::Value& rpcResult)
      {
         handleOAuthTokenRpcResult(s_databricksConfigFile, s_databricksHost,
                                   rpcResult);
      },
      [](const Error& e)
      {
         // Note: this handler is for errors in the RPC layer, not error RPC
         // responses. Not much we can do but log.
         Error error = e;
         error.addProperty("description",
                           "Failed to retrieve Workbench-managed Databricks "
                           "credentials, which may prevent authentication from "
                           "working. Check that launcher-sessions-callback-address "
                           "is configured correctly");
         LOG_ERROR(error);
      });
}

void handleRpcResult(const json::Value& rpcResult)
{
   json::JsonRpcResponse response;
   if (!json::JsonRpcResponse::parse(rpcResult, &response))
   {
      LOG_ERROR_MESSAGE("Malformed JSON RPC response.");
      return;
   }

   // Use the existing RPC debugging mechanism.
   if (!system::getenv("RSTUDIO_SESSION_RPC_DEBUG").empty())
   {
      std::cout << "<<<" << std::endl;
      response.getRawResponse().writeFormatted(std::cout);
      std::cout << std::endl;
   }

   if (response.error().isObject())
   {
      json::Object err = response.error().getObject();
      int code = err["code"].getInt();
      if (code != json::errc::ExecutionError)
      {
         LOG_ERROR_MESSAGE("JSON RPC error: " + err["message"].getString());
         return;
      }

      // Execution errors have a nested error object.
      json::Object subErr = err["error"].getObject();

      // Probably a database error.
      LOG_ERROR_MESSAGE("JSON RPC error: " + subErr["message"].getString());
      return;
   }

   s_databricksEnabled = response.result().getBool();
}

core::Error initialize()
{
   s_databricksEnabled = session::options().getBoolOverlayOption(kDatabricksEnabled);

   // Only bother checking if license allows databricks if it's been enabled
   if (s_databricksEnabled)
   {
      std::string method("/feature_allowed");
      json::JsonRpcRequest request;
      request.method = method;

      json::Array params;
      params.push_back(kFeatureDatabricks);
      request.params = params;

      server_rpc::invokeServerRpcAsync(
         method, request.toJsonObject(),
         [=](const json::Value& rpcResult)
         {
            s_licenseTierChecked = true;
            handleRpcResult(rpcResult);
         },
         [](const Error& e)
         {
            // Note: this handler is for errors in the RPC layer, not error RPC
            // responses. Not much we can do but log. In theory one could
            // circumvent the license check for the Databricks pane by
            // intentionally misconfiguring Workbench's
            // launcher-callback-address setting, but this would break other
            // advanced features so I'm not sure it's worth worrying about.
            s_licenseTierChecked = true;
            Error error = e;
            error.addProperty("description", "Failed to verify license tier");
            LOG_ERROR(error);
         });
   }

   using namespace module_context;
   events().onSessionInfo.connect(onSessionInfo);

   // Check if there are Workbench-managed Databricks credentials.
   const std::string databricksEnv = system::getenv("DATABRICKS_CONFIG_FILE");
   if (databricksEnv.find("posit-workbench") != std::string::npos)
   {
      s_databricksHost = systemGetHostUrl();
      s_databricksConfigFile = FilePath(databricksEnv);

      Error error = s_databricksConfigFile.getParent().ensureDirectory();
      if (error)
      {
         return error;
      }

      LOG_INFO_MESSAGE("Attempting to write Databricks configuration into " +
                       s_databricksConfigFile.getAbsolutePath());

      // We don't need to stall session startup for this, because the worst that
      // can happen is that DATABRICKS_CONFIG_FILE is absent for a brief window
      // when the session starts.
      refreshCredentialsAsync();
   }
   else if (!databricksEnv.empty())
   {
      // This might happen if a user has DATABRICKS_CONFIG_HOME set in their
      // Bash profile or on the underlying Kubernetes/Slurm job.
      LOG_INFO_MESSAGE("Detected existing Databricks configuration in " +
                       databricksEnv + ", skipping");
   }
   else
   {
      const std::string databricksToken = system::getenv("DATABRICKS_TOKEN");
      s_databricksHost = systemGetHostUrl();
      if (databricksToken.empty() || s_databricksHost.empty())
      {
         LOG_INFO_MESSAGE("Databricks pane requires user-provided DATABRICKS_HOST and DATABRICKS_TOKEN");
      }
      else
      {
         LOG_INFO_MESSAGE("Databricks pane configured with a user-provided DATABRICKS_HOST and DATABRICKS_TOKEN");
      }
   }

   // Identify to Databricks that requests are coming from Workbench.
   s_useragent = system::getenv("SPARK_CONNECT_USER_AGENT");
   if (s_useragent.empty())
   {
      // This should never happen.
      s_useragent = "posit-workbench-rstudio/" RSTUDIO_VERSION;
   }

   // register rpc functions
   core::ExecBlock initBlock;
   initBlock.addFunctions()
     (boost::bind(module_context::registerRpcMethod, "databricks_request", databricksGetRpc))
     (boost::bind(module_context::registerRpcMethod, "databricks_get_connections", databricksGetConnections))
     (boost::bind(module_context::registerRpcMethod, "databricks_get_authentication_state", databricksGetAuthenticationState))
     (boost::bind(module_context::registerRpcMethod, "databricks_set_selected_cluster_id", databricksSetSelectedClusterId))
     (boost::bind(module_context::sourceModuleRFile, "SessionDatabricks.R"))
   ;
   return initBlock.execute();
}

} // namespace databricks
} // namespace modules
} // namespace session
} // namespace rstudio
