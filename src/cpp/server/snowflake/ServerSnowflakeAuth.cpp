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
#include <core/json/JsonRpc.hpp>
#include <core/system/Environment.hpp>
#include <core/system/Xdg.hpp>

#include <server/gatekeeper/FeatureGating.hpp>
#include <server/session/ServerSessionRpc.hpp>

#include "../openid_auth/OAuthUtils.hpp"
#include "../openid_auth/TokenStore.hpp"
#include "SnowflakeConfig.hpp"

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
   // Pick up ambient credentials from e.g. Snowpark Container Services.
   const std::string accountId = system::getenv("SNOWFLAKE_ACCOUNT");
   const std::string clientId = system::getenv("SNOWFLAKE_CLIENT_ID");
   const std::string clientSecret = system::getenv("SNOWFLAKE_CLIENT_SECRET");
   if (!accountId.empty() && !clientId.empty())
   {
      LOG_INFO_MESSAGE("Loading ambient Snowflake credentials: " + accountId);
      auto account = SnowflakeAccount(
         accountId, clientId, clientSecret, "Environment");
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

   // For each account, check if we have existing, non-expired credentials or if
   // we need to re-authenticate.
   const boost::posix_time::ptime deadline =
      boost::posix_time::second_clock::universal_time() - boost::posix_time::minutes(5);
   core::json::Array out;
   std::string scope, token, refreshToken;
   boost::posix_time::ptime expiry;
   bool exists;
   for (const auto& account : accounts)
   {
      exists = false;
      error = oauthToken(username, account.client.issuer, &scope, &token,
                         &refreshToken, &expiry, &exists, connection);
      if (error)
      {
         LOG_ERROR(error);
         out.push_back(account.toJson(false));
         continue;
      }
      else if (!exists || expiry <= deadline)
      {
         out.push_back(account.toJson(false));
         continue;
      }

      // Extract the user's Snowflake role from the token's scope.
      std::string role;
      std::vector<std::string> scopes;
      boost::split(scopes, scope, boost::is_any_of(" "));
      for (const auto& s : scopes)
      {
         if (boost::contains(s, "session:role:"))
         {
            role = s.substr(13);
            break;
         }
         else if (boost::contains(s, "session:role-encoded:"))
         {
            // Note: this doesn't do URL-decoding.
            role = s.substr(20);
            break;
         }
      }

      out.push_back(account.toJson(true, role));
   }
   response.setField("accounts", out);
   json::setJsonRpcResponse(response, pResponse);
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
   session_rpc::addHttpProxyHandler("/snowflake_accounts", listAccounts);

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
