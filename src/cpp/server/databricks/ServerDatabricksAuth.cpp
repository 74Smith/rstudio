/*
 * ServerDatabricksAuth.cpp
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

#include <boost/algorithm/string.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/system/Environment.hpp>
#include <core/system/Xdg.hpp>

#include <server/session/ServerSessionRpc.hpp>

#include "ServerDatabricksAuth.hpp"
#include "../openid_auth/TokenStore.hpp"
#include "DatabricksConfig.hpp"


using namespace rstudio::core;
using namespace rstudio::server::openid_auth;

namespace rstudio {
namespace server {
namespace databricks {

static constexpr const char* kDatabricksConfigFile = "databricks.conf";

DatabricksConfig& config()
{
   static DatabricksConfig s_config;
   return s_config;
}

void handleListDatabricksInstances(const std::string& username,
                                   const http::Request& request,
                                   http::Response* pResponse,
                                   boost::shared_ptr<database::IConnection> connection)
{
   const std::string& body = request.body();
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse Databricks Instances RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   const auto& instances = config().getInstances();

   // For each instance, check if we are already authenticated by looking for a
   // corresponding OAuth2 token in the database.
   for (const auto& it : instances)
   {
      const std::string issuer = it.url + "/oidc";
      std::set<std::string> scopes = it.scopes;
      if (scopes.empty())
      {
         scopes = { "all-apis", "offline_access" };
      }
      const std::string scope = boost::algorithm::join(scopes, " ");

      std::string token, refreshToken;
      boost::posix_time::ptime expiry;
      bool exists = false;
      error = oauthToken(username, issuer, scope, &token, &refreshToken, &expiry,
                         &exists, connection);
      bool authenticated = false;
      if (error)
      {
         LOG_ERROR(error);
         authenticated = false;
         continue;
      }

      if (!exists)
      {
         authenticated = false;
         continue;
      }

      // Check for expiry.
      authenticated = expiry > boost::posix_time::second_clock::universal_time();

      config().setInstanceAuthenticated(it.url, username, authenticated);
   }

   // If there are no Databricks instances available, inform the client via the
   // 'false' result.
   json::JsonRpcResponse response;
   response.setResult(!instances.empty());
   if (instances.empty())
   {
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   response.setField("instances", config().toJson(username));
   json::setJsonRpcResponse(response, pResponse);
}

Error initialize()
{
   // For use from the Homepage, no auth cookie required.
   auto listDatabricksInstances = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleListDatabricksInstances(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   session_rpc::addHttpProxyHandler("/databricks_instances", listDatabricksInstances);

   // Check for a Databricks configuration set for the server itself via the
   // standard Databricks environment variables. We do this first so that
   // instances configured via the environment take precedence over those
   // configured in the config file.
   const std::string url = system::getenv("DATABRICKS_HOST");
   const std::string clientId = system::getenv("DATABRICKS_CLIENT_ID");
   const std::string clientSecret = system::getenv("DATABRICKS_CLIENT_SECRET");
   if (!url.empty() && !clientId.empty())
   {
      auto instance = DatabricksInstance("environment", url, clientId, clientSecret, "Environment");
      Error error = config().addInstance(instance);
      if (error)
      {
         // This shouldn't ever happen since we are adding it first
         return error;
      }
   }

   // Find the Databricks config file.
   const FilePath configPath = core::system::xdg::systemConfigFile(kDatabricksConfigFile);
   if (configPath.exists())
   {
      Error error = config().load(configPath);
      if (error)
      {
         return error;
      }
   }

   // Register OAuth clients for each Databricks instance.
   for (const auto& it : config().getInstances())
   {
      Error error = registerOAuthClient(it.url + "/oidc", it.url + "/oidc/v1/token",
                                  it.clientId, it.clientSecret);
      if (error)
      {
         return error;
      }
   }

   return Success();
}

} // namespace databricks
} // namespace server
} // namespace rstudio
