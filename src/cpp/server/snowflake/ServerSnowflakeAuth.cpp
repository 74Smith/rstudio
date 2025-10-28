/*
 * ServerSnowflakeAuth.cpp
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

#include "ServerSnowflakeAuth.hpp"

#include <core/http/TcpIpBlockingClientSsl.hpp>
#include <core/http/URL.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/system/Environment.hpp>
#include <core/system/Xdg.hpp>
#include <core/Result.hpp>

#include <server/gatekeeper/FeatureGating.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/session/ServerSessionRpc.hpp>

#include "../openid_auth/OAuthUtils.hpp"
#include "../openid_auth/TokenStore.hpp"
#include "SnowflakeConfig.hpp"

#include "../external_apps/ServerAppRoles.hpp"

using namespace rstudio::core;
using namespace rstudio::server::openid_auth;

namespace rstudio {
namespace server {
namespace snowflake {

static constexpr const char* kSnowflakeConfigFile = "snowflake.conf";

SnowflakeConfig& config()
{
   static SnowflakeConfig s_config;
   return s_config;
}

Error loadSnowflakeConfig()
{
   config().clear();

   // Pick up ambient credentials from e.g. Snowpark Container Services.
   const std::string accountId = system::getenv("SNOWFLAKE_ACCOUNT");
   const std::string clientId = system::getenv("SNOWFLAKE_CLIENT_ID");
   const std::string clientSecret = system::getenv("SNOWFLAKE_CLIENT_SECRET");
   if (!accountId.empty() && !clientId.empty())
   {
      LOG_INFO_MESSAGE("Loading ambient Snowflake credentials: " + accountId);
      auto account = SnowflakeAccount(accountId, clientId, clientSecret);
      auto error = config().addAccount(account);
      if (error)
      {
         LOG_WARNING_MESSAGE(
            "Failed to add Snowflake account from environment: " +
               error.getMessage());
      }
   }

   // Load additional accounts from the configuration file
   const FilePath configPath = 
      core::system::xdg::systemConfigFile(kSnowflakeConfigFile);
   if (configPath.exists())
   {
      LOG_INFO_MESSAGE("Loading Snowflake accounts from " +
          configPath.getAbsolutePath());

      auto errors = config().load(configPath);
      if (errors)
      {
         for (const auto& error : errors.getErrors())
         {
            LOG_ERROR(error);
         }
         return systemError(boost::system::errc::protocol_error,
                            "Failed to load snowflake config",
                            ERROR_LOCATION);
      }
   }

   // Register OAuth clients for each Snowflake account.
   for (const auto& it : config().getAccounts())
   {
      Error error = registerOAuthClient(it.client.issuer,
                                        it.client.tokenUrl,
                                        it.client.id,
                                        it.client.secret);
      if (error)
      {
         return error;
      }
   }

   return Success();
}

std::vector<SnowflakeRole> getRoles(const std::string& username,
                           const SnowflakeAccount& account,
                           boost::shared_ptr<database::IConnection> connection)
{
   const auto rolesResult = external_apps::appRolesStore().getRoles(
       username, "snowflake", account.accountId);

   std::vector<SnowflakeRole> roles;
   if (!rolesResult)
   {
      LOG_ERROR(
          Error(json::errc::ExecutionError,
                "Failed to get roles for user " + username + " from database",
                rolesResult.error(),
                ERROR_LOCATION));
   }
   else
   {
      for (const auto& role : rolesResult.value())
      {
         bool authenticated = false;
         bool exists = false;

         // For each role, check if we have existing, non-expired credentials
         // or if we need to re-authenticate.
         const boost::posix_time::ptime deadline =
             boost::posix_time::second_clock::universal_time() -
             boost::posix_time::minutes(5);
         std::string expectedScope = "refresh_token session:role:" + role.name;
         std::string token, refreshToken;
         boost::posix_time::ptime expiry;
         Error error = oauthToken(username,
                                  account.client.issuer,
                                  &expectedScope,
                                  &token,
                                  &refreshToken,
                                  &expiry,
                                  &exists,
                                  true /* allowRefresh */,
                                  false /* forceRefresh */,
                                  connection);
         if (error)
         {
            LOG_ERROR(error);
         }
         else if (exists && expiry > deadline)
         {
            authenticated = true;
         }

         roles.push_back(SnowflakeRole(role.instanceId, role.name, authenticated));
      }
   }
   return roles;
}

Result<std::string> snowflakeApiToken(const std::string& username,
                                      const SnowflakeAccount& account,
                                      boost::shared_ptr<database::IConnection> connection)
{
   bool exists = false;
   std::string scope, token;
   Error error = validTokenForIssuer(username,
                                    account.client.issuer,
                                    &token,
                                    &scope,
                                    &exists,
                                    connection);
   if (error)
   {
      LOG_ERROR(
         Error(json::errc::ExecutionError,
               "Error when searching for token for user " + username + 
                  " and Snowflake account " + account.accountId,
               error,
               ERROR_LOCATION));
      return Unexpected(error);
   }
   if (!exists)
   {
      // If we don't have a valid token, we can't call the Snowflake API.
      // An expired token isn't technically an error, but we want to signal to
      // the caller that no valid token exists.
      LOG_DEBUG_MESSAGE(
         "A token for user " + username + " and Snowflake account " +
            account.accountId + " does not exist or has expired");
      return Unexpected(Error(json::errc::Unauthorized,
                              "No valid token for user " + username +
                              " and Snowflake account " + account.accountId,
                              ERROR_LOCATION));
   }

   return token;
}

/**
 * This function constructs the expected scope for a role by stripping any
 * enclosing double quotes from the given role identifier.
 * 
 * Snowflake allows role identifiers to be enclosed in double quotes, but the
 * quotes are not present in the token scope returned by the OAuth token
 * endpoint. As this becomes the value stored by Workbench, when searching for a
 * token we construct the expected scope as such (without any enclosing quotes).
 */
std::string expectedScopeForSnowflakeRole(const std::string snowflakeRole)
{
   std::string role = snowflakeRole;
   if (boost::algorithm::starts_with(role, "\"") &&
       boost::algorithm::ends_with(role, "\""))
   {
      role = role.substr(1, role.size() - 2);
   }

   return "refresh_token session:role:" + role;
}

bool isRoleAuthenticated(const std::string& roleName,
                         const std::string& username,
                         const SnowflakeAccount& account,
                         boost::shared_ptr<database::IConnection> connection)
{
   bool authenticated = false;
   bool exists = false;
   std::string expectedScope = expectedScopeForSnowflakeRole(roleName);
   const boost::posix_time::ptime deadline =
         boost::posix_time::second_clock::universal_time() -
         boost::posix_time::minutes(5);
   std::string token, refreshToken;
   boost::posix_time::ptime expiry;
   Error error = oauthToken(username,
                           account.client.issuer,
                           &expectedScope,
                           &token,
                           &refreshToken,
                           &expiry,
                           &exists,
                           true /* allowRefresh */,
                           false /* forceRefresh */,
                           connection);
   if (error)
   {
      LOG_ERROR(error);
   }
   else if (exists && expiry > deadline)
   {
      authenticated = true;
   }

   return authenticated;
}

Result<std::vector<SnowflakeRole>> refreshRoles(const std::string& username,
                                                const SnowflakeAccount& account,
                                                boost::shared_ptr<database::IConnection> connection)
{
   // Get a valid token for the Snowflake API
   auto tokenResult = snowflakeApiToken(username, account, connection);
   if (!tokenResult)
   {
      return Unexpected(tokenResult.error());
   }

   const std::string& token = tokenResult.value();
   auto rolesResult = snowflakeApiClient().getCurrentAvailableRoles(account, token);
   if (!rolesResult)
   {
      LOG_ERROR(
          Error(json::errc::ExecutionError,
               "Snowflake API returned error when refreshing roles for user " +
                  username + " and account " + account.accountId,
               rolesResult.error(),
               ERROR_LOCATION));
      return Unexpected(rolesResult.error());
   }

   const auto roleArray = rolesResult.value();
   std::vector<std::string> roleNames;
   std::vector<SnowflakeRole> snowflakeRoles;
   for (const auto& r : roleArray)
   {
      std::string roleName = r.getString();
      bool authenticated = isRoleAuthenticated(roleName, username, account, connection);
      roleNames.push_back(roleName);
      snowflakeRoles.push_back(SnowflakeRole(account.accountId, roleName, authenticated));
   }

   // Update the database with the refreshed roles
   Error error = external_apps::appRolesStore().setInstanceRoles(
                        username, "snowflake", account.accountId, roleNames);
   if (error)
   {
      // If we failed to update the roles in the database, log an error but
      // continue to return the refreshed roles.
      LOG_ERROR(
          Error(json::errc::ExecutionError,
                "Failed to update Snowflake roles in database for user " + username,
                error,
                ERROR_LOCATION));
   }

   return snowflakeRoles;
}

void handleListAccounts(const std::string& username,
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
                                "Failed to parse Snowflake accounts RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   // If not supported by the license then respond as if there are no Snowflake
   // accounts available.
   json::JsonRpcResponse response;
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::DelegatedCredentials))
   {
      response.setResult(false);
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   // If there are no Snowflake accounts available, inform the client via the
   // 'false' result.
   const auto& accounts = config().getAccounts();
   response.setResult(!accounts.empty());
   if (accounts.empty())
   {
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   core::json::Array out;
   for (const auto& account : accounts)
   {
      out.push_back(account.toJson());
   }
   response.setField("accounts", out);
   json::setJsonRpcResponse(response, pResponse);
}

void handleListRoles(const std::string& username,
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
                                "Failed to parse Snowflake roles RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   // If not supported by the license then respond as if there are no Snowflake
   // roles available.
   json::JsonRpcResponse response;
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::DelegatedCredentials))
   {
      response.setResult(false);
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   const auto& accounts = config().getAccounts();
   if (accounts.empty())
   {
      response.setResult(false);
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   core::json::Array out;
   for (const auto& account : accounts)
   {
      auto roles = getRoles(username, account, connection);
      for (const auto& role : roles)
      {
         out.push_back(role.toJson());
      }
   }
   response.setResult(true);
   response.setField("roles", out);
   response.setField("refresh_allowed", getServerBoolOption(kAllowRefreshSnowflakeRoles));
   json::setJsonRpcResponse(response, pResponse);
}

void handleRefreshRoles(const std::string& username,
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
                                "Failed to parse Snowflake refresh roles RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   // If not supported by the license then respond as if there are no Snowflake
   // roles available.
   json::JsonRpcResponse response;
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::DelegatedCredentials))
   {
      response.setResult(false);
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   if (!getServerBoolOption(kAllowRefreshSnowflakeRoles))
   {
      // If the feature is disabled, return a message to the client
      response.setField("message", "Refreshing Snowflake roles has been disabled");
      response.setResult(false);
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   const auto& accounts = config().getAccounts();
   if (accounts.empty())
   {
      response.setResult(false);
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   core::json::Array out;
   for (const auto& account : accounts)
   {
      std::vector<SnowflakeRole> rolesOut;
      const auto rolesResult = refreshRoles(username, account, connection);
      if (!rolesResult)
      {
         // If we fail to refresh the roles from the API, fall back to database.
         LOG_DEBUG_MESSAGE(
            "Could not refresh Snowflake roles for user " + username +
               " and account " + account.accountId + 
               ". Falling back to database.");
         rolesOut = getRoles(username, account, connection);
      } else {
         rolesOut = rolesResult.value();
      }

      for (const auto& role : rolesOut)
      {
         out.push_back(role.toJson());
      }
   }

   response.setResult(true);
   response.setField("roles", out);
   json::setJsonRpcResponse(response, pResponse);
}

const SnowflakeApiClient& snowflakeApiClient()
{
   static SnowflakeApiClient s_apiClient(
         [](const http::Request& request, http::Response* pResponse)
         {
            return sendSslRequest(
               request.host(), "443", true, request, pResponse);
         });
   return s_apiClient;
}

Error initialize()
{
   // For use from the Homepage, no auth cookie required.
   auto listAccounts =
       [](const std::string& username,
          boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleListAccounts(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   auto listRoles = [](const std::string& username,
                       boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleListRoles(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   auto refreshRoles = [](const std::string& username,
                          boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleRefreshRoles(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   session_rpc::addHttpProxyHandler("/snowflake_accounts", listAccounts);
   session_rpc::addHttpProxyHandler("/snowflake_roles", listRoles);
   session_rpc::addHttpProxyHandler("/refresh_snowflake_roles", refreshRoles);

   return loadSnowflakeConfig();
}

bool reloadConfiguration()
{
   Error error = loadSnowflakeConfig();
   if (error)
      LOG_ERROR(error);
   return !error;
}

} // namespace snowflake
} // namespace server
} // namespace rstudio
