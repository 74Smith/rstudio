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
#include "ServerDatabricksAuth.hpp"

#include <boost/algorithm/string.hpp>

#include <core/http/TcpIpBlockingClientSsl.hpp>
#include <core/http/URL.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/system/Environment.hpp>
#include <core/system/Xdg.hpp>

#include <server/gatekeeper/FeatureGating.hpp>
#include <server/session/ServerSessionRpc.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include "../openid_auth/OAuthUtils.hpp"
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
      auto instance = DatabricksInstance(
          "environment", url, clientId, clientSecret, "Environment");
      config().addInstance(instance);
   }

   // Find the Databricks config file.
   const FilePath configPath =
       core::system::xdg::systemConfigFile(kDatabricksConfigFile);
   if (configPath.exists())
   {
      auto errors = config().load(configPath);
      if (errors)
      {
         for (const auto& error : errors.getErrors())
         {
            LOG_ERROR(error);
         }
         return systemError(boost::system::errc::protocol_error,
                            "Failed to load databricks config",
                            ERROR_LOCATION);
      }
   }

   // Configure OAuth URLs for each instance.
   const auto configureOidcEndpoints =
       [](const DatabricksInstance& instance) -> OidcEndpoints
   {
      const auto& instanceUrl = instance.url;

      // If the instance is an Azure instance, we need to use a different
      // discovery method. /oidc/.well-known/openid-configuration is valid for
      // Azure endpoints, but does not return the v2.0 endpoints that we need
      // for user_impersonation to work correctly. Instead, we need to use the
      // v2.0 authorize endpoint and get the redirect url from the response to
      // get the full Azure login path. The databricks SDK does the same thing.
      if (instance.isAzure)
      {
         http::Request request;
         const auto endpoint = instance.url + "/oidc/oauth2/v2.0/authorize";
         http::URL url(endpoint);
         request.setHost(url.host());
         request.setUri(endpoint);
         request.setMethod("GET");

         http::Response response;
         Error error =
             http::sendSslRequest(url.host(), "443", true, request, &response);
         if (error)
         {
            LOG_ERROR(error);
            return {"", ""};
         }

         std::string headers = "";
         for(const auto& header : response.headers())
         {
            headers += header.name + ": " + header.value + "\n";
         }

         // get the authorization endpoint from the location
         const auto authUrl = response.headerValue("location");
         if (authUrl.empty())
         {
            LOG_ERROR(systemError(
                boost::system::errc::protocol_error,
                "Unable to set OIDC endpoints for Databricks instance " +
                    instance.url +
                    ". Failed to get Azure authorization endpoint from "
                    "location "
                    "header",
                ERROR_LOCATION));
            return {instanceUrl + "", ""};
         }
         auto tokenUrl = authUrl;
         boost::algorithm::replace_all(tokenUrl, "/authorize", "/token");
         return {authUrl, tokenUrl};
      }

      // The auth URL is the URL that the user will be redirected to in order to
      // authenticate with the Databricks instance. We can find this URL using
      // the Databricks instance's OpenID Connect discovery metadata endpoint.
      std::string authUrl;
      std::string tokenUrl;
      Error error =
          discoverTokenEndpoints(instanceUrl + "/oidc", &authUrl, &tokenUrl);
      if (error)
      {
         error = systemError(
             boost::system::errc::protocol_error,
             "Unable to set OIDC endpoints for Databricks instance " +
                 instance.url + ". Using default token endpoints: " + instanceUrl +
                 "/oidc/v1/authorize and " + instanceUrl + "/oidc/v1/token",
             error,
             ERROR_LOCATION);
         LOG_ERROR(error);
         // return a default here that might work for some instances
         return {instanceUrl + "/oidc/v1/authorize",
                 instanceUrl + "/oidc/v1/token"};
      }

      return {authUrl, tokenUrl};
   };

   // TODO - A potential improvement if discovery fails: schedule retries
   //        for each instance. This would allow us to recover from transient
   //        errors in the Databricks instance.
   config().configureOidcEndpoints(configureOidcEndpoints);

   // Register OAuth clients for each Databricks instance.
   for (const auto& it : config().getInstances())
   {
      Error error = registerOAuthClient(it.url + "/oidc",
                                        it.oidcEndpoints.tokenUrl,
                                        it.clientId,
                                        it.clientSecret);
      if (error)
      {
         return error;
      }
   }

   return Success();
}

bool s_disabled = true;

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

bool getDatabricksInstanceScopes(const std::string& instanceUrl,
                                 std::string* pScopes)
{
   return config().getInstanceScopes(instanceUrl, pScopes);
}

Error initialize()
{
   // For use from the Homepage, no auth cookie required.
   auto listDatabricksInstances =
       [](const std::string& username,
          boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleListDatabricksInstances(
          username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   session_rpc::addHttpProxyHandler("/databricks_instances",
                                    listDatabricksInstances);

   // Always set up RPC endpoint, but if not allowed by license or if databricks
   // is disabled, don't load the config
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::Databricks))
   {
      return Success();
   }

   // Don't load the config if Databricks is explicitly disabled.
   if (getServerStringOption(kDatabricksEnabled) == "0")
   {
      return Success();
   }

   s_disabled = false;
   return loadDatabricksConfig();
}

bool enabled()
{
   if (s_disabled)
   {
      // Explicitly disabled.
      return false;
   }
   else if (getServerStringOption(kDatabricksEnabled) == "auto")
   {
      // Enabled if and only if there are configured workspaces.
      return !config().getInstances().empty();
   }
   else
   {
      // Explicitly enabled.
      return true;
   }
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
