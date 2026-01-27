/*
 * TokenStore.hpp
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

#ifndef TOKEN_STORE_HPP
#define TOKEN_STORE_HPP

#include <shared_core/Error.hpp>
#include <shared_core/json/Json.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/Result.hpp>

#include <server_core/ServerDatabase.hpp>

#include "OAuthUtils.hpp"

namespace rstudio {
namespace server {
namespace openid_auth {

struct OauthToken
{
   std::string scope;
   std::string token;
   std::string refreshToken;
   boost::posix_time::ptime expiry;
   bool exists = false;
   std::string integrationUuid;

   OauthToken() : expiry(boost::posix_time::from_time_t(0)), exists(false) {}
};

struct OauthClient
{
   std::string issuer;
   std::string tokenUrl;
   std::string clientId;
   std::string clientSecret;
   TokenEndpointAuthMethod tokenEndpointAuthMethod;
   std::string integrationUuid;
   bool exists = false;

   OauthClient() : tokenEndpointAuthMethod(TokenEndpointAuthMethod::ClientSecretBasic), exists(false) {}
};

struct OauthClientIdentifier
{
   boost::optional<std::string> issuer;
   boost::optional<std::string> clientId;
   boost::optional<std::string> uuid;

   static OauthClientIdentifier fromIssuer(const std::string& issuer,
                                           const std::string& clientId = std::string())
   {
      OauthClientIdentifier id;
      id.issuer = issuer;
      if (!clientId.empty())
         id.clientId = clientId;
      return id;
   }

   static OauthClientIdentifier fromUuid(const std::string& uuid)
   {
      OauthClientIdentifier id;
      id.uuid = uuid;
      return id;
   }

   bool hasIssuer() const { return issuer.has_value(); }
   bool hasClientId() const { return clientId.has_value(); }
   bool hasUuid() const { return uuid.has_value(); }
};

core::Error registerAwsWebIdentity(const std::string& username,
                                   const std::string& idToken,
                                   const std::vector<std::string>& roleArns,
                                   const std::string& roleSessionName,
                                   const boost::posix_time::ptime& expiry,
                                   const std::string& refreshToken = std::string(),
                                   boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Error awsWebIdentity(const std::string& username,
                           core::json::Object* pIdentity,
                           bool* pExists,
                           boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Error registerIdentityToken(const std::string& username,
                                  const std::string& idToken,
                                  const boost::posix_time::ptime& expiry,
                                  const std::string& refreshToken,
                                  boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Error identityToken(const std::string& username,
                          core::json::Object* pIdentity,
                          bool* pExists,
                          boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Error updateStoredToken(const std::string& username,
                              const std::string& idToken,
                              const boost::posix_time::ptime& expiry,
                              const std::string& refreshToken = std::string(),
                              boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Error maybeRegisterIdentity(const std::string& username,
                                  const core::json::Object& openIdResponse,
                                  const std::string& awsRoleArnClaim,
                                  const std::string& awsRoleSessionNameClaim,
                                  boost::shared_ptr<core::database::IConnection> connection =
                                      boost::shared_ptr<core::database::IConnection>());

core::Error registerOAuthToken(const std::string& username,
                               const std::string& clientUuid,
                               const std::string& scope,
                               const std::string& accessToken,
                               const boost::posix_time::ptime& expiry,
                               const std::string& refreshToken,
                               boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Result<OauthToken> oauthToken(const std::string& username,
                                    const OauthClientIdentifier& identifier,
                                    const std::string& scope = std::string(),
                                    bool allowRefresh = false,
                                    bool forceRefresh = false,
                                    boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Error clearOAuthTokens(const std::string& username,
                             const std::string& issuer,
                             boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Result<core::json::Array> oauthTokens(const std::string& username,
                                            const std::string& issuer,
                                            boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Error ensureOAuthClientUuids(boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Error registerOAuthClient(const std::string& issuer,
                                const std::string& tokenUrl,
                                const std::string& clientId,
                                const std::string& clientSecret,
                                const TokenEndpointAuthMethod tokenEndpointAuthMethod = TokenEndpointAuthMethod::ClientSecretBasic,
                                boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Result<OauthClient> oauthClient(const OauthClientIdentifier& identifier,
                                      boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

// Queries the database for a valid token for the given user and issuer.
core::Error validTokenForIssuer(const std::string& username,
                                const std::string& issuer,
                                std::string* pToken,
                                std::string* pScope,
                                bool* pExists,
                                boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

// RPC handler for querying a user's AWS roles, if any, from the homepage.
void handleListAwsRoles(const std::string& username,
                        const core::http::Request& request,
                        core::http::Response* pResponse,
                        boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

// RPC handler for modifying a user's AWS roles directly. Admin-only.
void handleSetAwsRoles(const std::string& username,
                       const core::http::Request& request,
                       core::http::Response* pResponse,
                       boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

// RPC handler for querying a user's OIDC token, if any, from a session.
void handleGetIdToken(const std::string& username,
                      const core::http::Request& request,
                      core::http::Response* pResponse,
                      boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

// RPC handler for retrieving an OAuth 2.0 token for an Azure service Workbench
// has delegated permissions for via Entra ID.
void handleGetDelegatedAzureToken(const std::string& username,
                                  const core::http::Request& request,
                                  core::http::Response* pResponse,
                                  const std::string& tokenEndpoint = std::string(),
                                  boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

// RPC handler for completing the exchange portion of an OAuth 2.0 authorization
// code flow on behalf of the frontend.
void handleExchangeOAuthCode(const std::string& username,
                             const core::http::Request& request,
                             core::http::Response* pResponse,
                             boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

// RPC handler for retrieving an OAuth 2.0 token stored by Workbench on behalf
// of the frontend.
void handleGetOAuthToken(const std::string& username,
                         const core::http::Request& request,
                         core::http::Response* pResponse,
                         boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

// RPC handler for deleting the OAuth 2.0 tokens stored by Workbench for a given
// issuer.
void handleDeleteOAuthTokens(const std::string& username,
                             const core::http::Request& request,
                             core::http::Response* pResponse,
                             boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Error registerRpcHandlers();

} // namespace openid_auth
} // namespace server
} // namespace rstudio

#endif // TOKEN_STORE_HPP
