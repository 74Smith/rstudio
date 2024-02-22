/*
 * OAuthUtils.hpp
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

#ifndef OAUTH_UTILS_HPP
#define OAUTH_UTILS_HPP

#include <shared_core/json/Json.hpp>
#include <core/http/Response.hpp>

namespace rstudio {
namespace server {
namespace openid_auth {

// discoverTokenEndpoints tries to determine the auth and token URLs for the IdP
// using the OIDC discovery mechanism. The auth URL can then be used to initiate
// an OAuth flow, and the token endpoint can be used to refresh stored tokens.
// A nullptr can be passed for either of the output parameters if the caller is
// only interested in one of the URLs.
core::Error discoverTokenEndpoints(const std::string& issuer,
                                std::string* pOutAuthUrl,
                                std::string* pOutTokenUrl);

// requestUpdatedToken executes the OAuth refresh token flow, which should
// exchange a refresh token for a newly-minted access token (and potentially new
// OIDC and refresh tokens, as well).
core::Error requestUpdatedToken(const std::string& endpoint,
                                const std::string& clientId,
                                const std::string& clientSecret,
                                const std::string& refreshToken,
                                core::json::Object* pResult,
                                const std::string& scope = std::string());

// exchangeCodeForToken executes the exchange portion of an OAuth authorization
// code flow, which should exchange the code (and verifier) for an access token
// and possibly a refresh token depending on the scope.
core::Error exchangeCodeForToken(const std::string& endpoint,
                                 const std::string& clientId,
                                 const std::string& clientSecret,
                                 const std::string& redirectUri,
                                 const std::string& code,
                                 const std::string& codeVerifier,
                                 core::json::Object* pResult);

// Extract the auth URL and the token URL from an OIDC discovery metadata response. Exposed
// primarily for testing.
core::Error parseDiscoverTokenEndpointResponse(const core::http::Response& response,
                                               std::string* pOutAuthUrl,
                                               std::string* pOutTokenUrl);

// Extract the OIDC token from an OAuth token response. Exposed primarily for
// testing.
core::Error parseTokenResponse(const core::http::Response& response,
                               core::json::Object* pResult);

// A general-purpose OAuth client.
struct OAuthClient
{
   std::string id;
   std::string secret;
   std::string issuer;
   std::string authUrl;
   std::string tokenUrl;

   OAuthClient(
      const std::string& clientId = std::string(),
      const std::string& clientSecret = std::string())
      : id(clientId),
        secret(clientSecret)
   {
   }
};

} // namespace openid_auth
} // namespace server
} // namespace rstudio

#endif // OAUTH_UTILS_HPP
