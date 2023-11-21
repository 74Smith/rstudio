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

#include <server/feature_gating/FeatureGating.hpp>
#include <server/session/ServerSessionRpc.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include "ServerDatabricksAuth.hpp"
#include "../openid_auth/TokenStore.hpp"
#include "DatabricksConfig.hpp"

using namespace rstudio::core;
using namespace rstudio::server::openid_auth;

namespace rstudio {
namespace server {
namespace databricks {

static constexpr const char* kDatabricksConfigFile = "databricks.conf";

namespace {

DatabricksConfig& config()
{
   static DatabricksConfig s_config;
   return s_config;
}

Error loadDatabricksConfig()
{
   config().clear();

   // Check for a Databricks configuration set for the server itself via the
   // standard Databricks environment variables. We do this first so that
   // instances configured via the environment take precedence over those
   // configured in the config file.
   // note: a config reload won't actually pick up changes to the environment
   const std::string url = system::getenv("DATABRICKS_HOST");
   const std::string clientId = system::getenv("DATABRICKS_CLIENT_ID");
   const std::string clientSecret = system::getenv("DATABRICKS_CLIENT_SECRET");
   if (!url.empty() && !clientId.empty())
   {
      auto instance = DatabricksInstance("environment", url, clientId, clientSecret, "Environment");
      config().addInstance(instance);
   }

   // Find the Databricks config file.
   const FilePath configPath = core::system::xdg::systemConfigFile(kDatabricksConfigFile);
   if (configPath.exists())
   {
      auto errors = config().load(configPath);
      if (errors)
      {
         for(const auto& error : errors.getErrors())
         {
            LOG_ERROR(error);
         }
         return systemError(boost::system::errc::protocol_error,
                            "Failed to load databricks config", ERROR_LOCATION);
      }
   }

   // Register OAuth clients for each Databricks instance.
   for (const auto& it : config().getInstances())
   {
      Error error = registerOAuthClient(it.url + "/oidc",
                                        it.url + "/oidc/v1/token",
                                        it.clientId,
                                        it.clientSecret);
      if (error)
      {
         return error;
      }
   }

   return Success();
}

} // anonymous namespace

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

   // If not supported by the license then respond as if there are
   // no Databricks instances available
   json::JsonRpcResponse response;
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::Databricks))
   {
      response.setResult(false);
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   // If there are no Databricks instances available, inform the client via the
   // 'false' result.
   const auto& instances = config().getInstances();
   response.setResult(!instances.empty());
   if (instances.empty())
   {
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   // Predicate function to check if we are already authenticated by looking for
   // a corresponding OAuth2 token in the database.
   const auto isInstanceAuthenticated =
       [&username, &connection](const DatabricksInstance& instance)
   {
      const std::string issuer = instance.url + "/oidc";
      std::set<std::string> scopes = instance.scopes;
      if (scopes.empty())
      {
         scopes = {"all-apis", "offline_access"};
      }
      const std::string scope = boost::algorithm::join(scopes, " ");

      std::string token, refreshToken;
      boost::posix_time::ptime expiry;
      bool exists = false;
      Error error = oauthToken(username,
                               issuer,
                               scope,
                               &token,
                               &refreshToken,
                               &expiry,
                               &exists,
                               connection);
      bool authenticated = false;
      if (error)
      {
         LOG_ERROR(error);
         authenticated = false;
      }
      else if (!exists)
      {
         authenticated = false;
      }
      else
      {
         authenticated =
             expiry > boost::posix_time::second_clock::universal_time();
      }

      return authenticated;
   };

   response.setField("instances", config().toJson(isInstanceAuthenticated));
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

   // Always set up RPC endpoint, but if not allowed by license or if databricks
   // is disabled, don't load the config
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::Databricks) ||
       !getServerBoolOption(kDatabricksEnabled))
      return Success();

   return loadDatabricksConfig();
}

bool reloadConfiguration()
{
   Error error = loadDatabricksConfig();
   if (error)
      LOG_ERROR(error);
   return !error;
}

} // namespace databricks
} // namespace server
} // namespace rstudio
