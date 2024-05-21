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

#include <server/gatekeeper/FeatureGating.hpp>
#include <server/session/ServerSessionRpc.hpp>

#include "../openid_auth/OAuthUtils.hpp"
#include "../openid_auth/TokenStore.hpp"

using namespace rstudio::core;
using namespace rstudio::server::openid_auth;

namespace rstudio {
namespace server {
namespace snowflake {

struct Account
{
   std::string accountId;
   OAuthClient client;
   std::string displayName;

   Account(
      const std::string& accountId = std::string(),
      const std::string& clientId = std::string(),
      const std::string& clientSecret = std::string(),
      const std::string& displayName = std::string())
      : accountId(accountId),
        client(OAuthClient(clientId, clientSecret)),
        displayName(displayName)
   {
      client.issuer = "https://" + accountId + ".snowflakecomputing.com/oauth";
      client.authUrl = client.issuer + "/authorize";
      client.tokenUrl = client.issuer + "/token-request";
      if (displayName.empty())
      {
         // Construct an account display name like "ACCOUNT_NAME" (which will
         // match Snowflake user expectations) from an account identifier of the
         // form <orgname>-<account-name>, when possible.
         const auto& it = accountId.find("-");
         if (it != std::string::npos)
         {
            this->displayName = accountId.substr(it + 1);
            boost::replace_all(this->displayName, "-", "_");
            boost::to_upper(this->displayName);
         }
      }
   }

   core::json::Object toJson(bool authenticated,
                             const std::string& role = "") const
   {
      core::json::Object out;
      out["accountId"] = accountId;
      out["authenticated"] = authenticated;
      out["client_id"] = client.id;
      out["issuer"] = client.issuer;
      out["auth_url"] = client.authUrl;
      out["token_url"] = client.tokenUrl;
      out["role"] = role;
      if (!displayName.empty())
      {
         out["display_name"] = displayName;
      }
      return out;
   }

   bool operator==(const Account& other) const
   {
      return accountId == other.accountId;
   }
};

std::vector<Account> getAccounts()
{
   std::vector<Account> out;
   if (system::getenv("SNOWFLAKE_ACCOUNT").empty() ||
       system::getenv("SNOWFLAKE_CLIENT_ID").empty())
   {
      return out;
   }

   // Pick up ambient credentials from e.g. Snowpark Container Services.
   out.push_back(
      Account(system::getenv("SNOWFLAKE_ACCOUNT"),
              system::getenv("SNOWFLAKE_CLIENT_ID"),
              system::getenv("SNOWFLAKE_CLIENT_SECRET")));

   return out;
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
   const auto& accounts = getAccounts();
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

   // Register OAuth clients for each Snowflake account.
   for (const auto& it : getAccounts())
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

} // namespace snowflake
} // namespace server
} // namespace rstudio
