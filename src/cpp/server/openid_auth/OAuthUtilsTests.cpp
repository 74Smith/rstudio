/*
 * OAuthUtilsTests.cpp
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

#include <gtest/gtest.h>

#include "OAuthUtils.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace openid_auth {

TEST(OAuthUtilsTest, OIDCDiscoveryRecoversOktaTokenEndpoint)
{
   http::Response resp;
   std::string authEndpoint;
   std::string tokenEndpoint;
   json::Object result;
   Error error;

   // This is a genuine response body from an Okta authorization server at
   // https://dev-513394.oktapreview.com/oauth2/aus17mi46jqeFP2KD0h8/.well-known/openid-configuration
   resp.setStatusCode(200);
   resp.setContentType("application/json");
   resp.setBody(R"__STR_LITERAL({
  "issuer": "https://dev-513394.oktapreview.com/oauth2/aus17mi46jqeFP2KD0h8",
  "authorization_endpoint": "https://dev-513394.oktapreview.com/oauth2/aus17mi46jqeFP2KD0h8/v1/authorize",
  "token_endpoint": "https://dev-513394.oktapreview.com/oauth2/aus17mi46jqeFP2KD0h8/v1/token",
  "userinfo_endpoint": "https://dev-513394.oktapreview.com/oauth2/aus17mi46jqeFP2KD0h8/v1/userinfo",
  "registration_endpoint": "https://dev-513394.oktapreview.com/oauth2/v1/clients",
  "jwks_uri": "https://dev-513394.oktapreview.com/oauth2/aus17mi46jqeFP2KD0h8/v1/keys",
  "response_types_supported": [
    "code",
    "id_token",
    "code id_token",
    "code token",
    "id_token token",
    "code id_token token"
  ],
  "response_modes_supported": [
    "query",
    "fragment",
    "form_post",
    "okta_post_message"
  ],
  "grant_types_supported": [
    "authorization_code",
    "implicit",
    "refresh_token",
    "password",
    "urn:ietf:params:oauth:grant-type:device_code"
  ],
  "subject_types_supported": [
    "public"
  ],
  "id_token_signing_alg_values_supported": [
    "RS256"
  ],
  "scopes_supported": [
    "openid",
    "profile",
    "email",
    "address",
    "phone",
    "offline_access",
    "device_sso"
  ],
  "token_endpoint_auth_methods_supported": [
    "client_secret_basic",
    "client_secret_post",
    "client_secret_jwt",
    "private_key_jwt",
    "none"
  ],
  "claims_supported": [
    "iss",
    "ver",
    "sub",
    "aud",
    "iat",
    "exp",
    "jti",
    "auth_time",
    "amr",
    "idp",
    "nonce",
    "name",
    "nickname",
    "preferred_username",
    "given_name",
    "middle_name",
    "family_name",
    "email",
    "email_verified",
    "profile",
    "zoneinfo",
    "locale",
    "address",
    "phone_number",
    "picture",
    "website",
    "gender",
    "birthdate",
    "updated_at",
    "at_hash",
    "c_hash"
  ],
  "code_challenge_methods_supported": [
    "S256"
  ],
  "introspection_endpoint": "https://dev-513394.oktapreview.com/oauth2/aus17mi46jqeFP2KD0h8/v1/introspect",
  "introspection_endpoint_auth_methods_supported": [
    "client_secret_basic",
    "client_secret_post",
    "client_secret_jwt",
    "private_key_jwt",
    "none"
  ],
  "revocation_endpoint": "https://dev-513394.oktapreview.com/oauth2/aus17mi46jqeFP2KD0h8/v1/revoke",
  "revocation_endpoint_auth_methods_supported": [
    "client_secret_basic",
    "client_secret_post",
    "client_secret_jwt",
    "private_key_jwt",
    "none"
  ],
  "end_session_endpoint": "https://dev-513394.oktapreview.com/oauth2/aus17mi46jqeFP2KD0h8/v1/logout",
  "request_parameter_supported": true,
  "request_object_signing_alg_values_supported": [
    "HS256",
    "HS384",
    "HS512",
    "RS256",
    "RS384",
    "RS512",
    "ES256",
    "ES384",
    "ES512"
  ],
  "device_authorization_endpoint": "https://dev-513394.oktapreview.com/oauth2/aus17mi46jqeFP2KD0h8/v1/device/authorize"
})__STR_LITERAL");

   EXPECT_FALSE(parseDiscoverTokenEndpointResponse(resp, &authEndpoint, &tokenEndpoint));
   EXPECT_TRUE(authEndpoint == "https://dev-513394.oktapreview.com/oauth2/aus17mi46jqeFP2KD0h8/v1/authorize");
   EXPECT_TRUE(tokenEndpoint == "https://dev-513394.oktapreview.com/oauth2/aus17mi46jqeFP2KD0h8/v1/token");
}

TEST(OAuthUtilsTest, OIDCDiscoveryRecoversAzureTokenEndpoint)
{
   http::Response resp;
   std::string authEndpoint;
   std::string tokenEndpoint;
   json::Object result;
   Error error;

   // This is a genuine response body from an Azure authorization server at
   // https://login.microsoftonline.com/common/.well-known/openid-configuration
   resp.setStatusCode(200);
   resp.setContentType("application/json");
   resp.setBody(R"__STR_LITERAL({
  "token_endpoint": "https://login.microsoftonline.com/common/oauth2/token",
  "token_endpoint_auth_methods_supported": [
    "client_secret_post",
    "private_key_jwt",
    "client_secret_basic"
  ],
  "jwks_uri": "https://login.microsoftonline.com/common/discovery/keys",
  "response_modes_supported": [
    "query",
    "fragment",
    "form_post"
  ],
  "subject_types_supported": [
    "pairwise"
  ],
  "id_token_signing_alg_values_supported": [
    "RS256"
  ],
  "response_types_supported": [
    "code",
    "id_token",
    "code id_token",
    "token id_token",
    "token"
  ],
  "scopes_supported": [
    "openid"
  ],
  "issuer": "https://sts.windows.net/{tenantid}/",
  "microsoft_multi_refresh_token": true,
  "authorization_endpoint": "https://login.microsoftonline.com/common/oauth2/authorize",
  "device_authorization_endpoint": "https://login.microsoftonline.com/common/oauth2/devicecode",
  "http_logout_supported": true,
  "frontchannel_logout_supported": true,
  "end_session_endpoint": "https://login.microsoftonline.com/common/oauth2/logout",
  "claims_supported": [
    "sub",
    "iss",
    "cloud_instance_name",
    "cloud_instance_host_name",
    "cloud_graph_host_name",
    "msgraph_host",
    "aud",
    "exp",
    "iat",
    "auth_time",
    "acr",
    "amr",
    "nonce",
    "email",
    "given_name",
    "family_name",
    "nickname"
  ],
  "check_session_iframe": "https://login.microsoftonline.com/common/oauth2/checksession",
  "userinfo_endpoint": "https://login.microsoftonline.com/common/openid/userinfo",
  "kerberos_endpoint": "https://login.microsoftonline.com/common/kerberos",
  "tenant_region_scope": null,
  "cloud_instance_name": "microsoftonline.com",
  "cloud_graph_host_name": "graph.windows.net",
  "msgraph_host": "graph.microsoft.com",
  "rbac_url": "https://pas.windows.net"
})__STR_LITERAL");

   EXPECT_FALSE(parseDiscoverTokenEndpointResponse(resp, &authEndpoint, &tokenEndpoint));
   EXPECT_TRUE(authEndpoint == "https://login.microsoftonline.com/common/oauth2/authorize");
   EXPECT_TRUE(tokenEndpoint == "https://login.microsoftonline.com/common/oauth2/token");
}

TEST(OAuthUtilsTest, UnexpectedOIDCResponsesGenerateErrors)
{
   http::Response resp;
   std::string authEndpoint;
   std::string tokenEndpoint;
   json::Object result;
   Error error;

   // Not OK.
   resp.setStatusCode(404);
   error = parseDiscoverTokenEndpointResponse(resp, nullptr, &tokenEndpoint);
   ASSERT_TRUE(error);
   EXPECT_TRUE(error.getCode() == boost::system::errc::protocol_error);
   EXPECT_TRUE(error.getProperty("description") == "OpenID Connect issuer discovery request failed: Not Found");

   // Not JSON.
   resp.setStatusCode(200);
   resp.setContentType("text/html");
   error = parseDiscoverTokenEndpointResponse(resp, nullptr, &tokenEndpoint);
   ASSERT_TRUE(error);
   EXPECT_TRUE(error.getCode() == boost::system::errc::protocol_error);
   EXPECT_TRUE(error.getProperty("description") == "Received non-JSON response from OpenID Connect issuer: text/html");

   // No body.
   resp.setStatusCode(200);
   resp.setContentType("application/json");
   error = parseDiscoverTokenEndpointResponse(resp, nullptr, &tokenEndpoint);
   ASSERT_TRUE(error);

   // Not a body we recognise.
   resp.setStatusCode(200);
   resp.setContentType("application/json");
   resp.setBody("{}");
   error = parseDiscoverTokenEndpointResponse(resp, nullptr, &tokenEndpoint);
   ASSERT_TRUE(error);
   EXPECT_TRUE(error.getCode() == boost::system::errc::protocol_error);
   EXPECT_TRUE(error.getProperty("description") == "Unexpected OpenID Connect issuer discovery metadata format, missing member token_endpoint");

   error = parseDiscoverTokenEndpointResponse(resp, &authEndpoint, nullptr);
   ASSERT_TRUE(error);
   EXPECT_TRUE(error.getCode() == boost::system::errc::protocol_error);
   EXPECT_TRUE(error.getProperty("description") == "Unexpected OpenID Connect issuer discovery metadata format, missing member authorization_endpoint");
}

TEST(OAuthUtilsTest, TokenResponsesAreParsedCorrectly)
{
   http::Response resp;
   std::string authEndpoint;
   std::string tokenEndpoint;
   json::Object result;
   Error error;

   // Okta/Azure-style responses with a new refresh token.
   resp.setStatusCode(200);
   resp.setContentType("application/json");
   resp.setBody(R"__STR_LITERAL({
    "access_token": "x",
    "expires_in": 3600,
    "id_token": "y",
    "refresh_token": "z",
    "token_type": "Bearer"
})__STR_LITERAL");
   error = parseTokenResponse(resp, &result);
   ASSERT_FALSE(error);
   EXPECT_TRUE(result["id_token"].getString() == "y");
   EXPECT_TRUE(result["refresh_token"].getString() == "z");

   // Cognito-style responses that don't contain a new refresh token.
   resp.setStatusCode(200);
   resp.setContentType("application/json");
   resp.setBody(R"__STR_LITERAL({
    "id_token": "y",
    "access_token": "x",
    "expires_in": 3600,
    "token_type": "Bearer"
})__STR_LITERAL");
   error = parseTokenResponse(resp, &result);
   ASSERT_FALSE(error);
   EXPECT_TRUE(result["id_token"].getString() == "y");
   EXPECT_FALSE(result.hasMember("refresh_token"));
}

TEST(OAuthUtilsTest, TokenExpiryIsParsedCorrectly)
{
   http::Response resp;
   std::string authEndpoint;
   std::string tokenEndpoint;
   json::Object result;
   Error error;

   resp.setStatusCode(200);
   resp.setContentType("application/json");
   resp.setBody(R"__STR_LITERAL({
    "access_token": "x",
    "expires_in": 3700,
    "id_token": "y",
    "refresh_token": "z",
    "token_type": "Bearer"
})__STR_LITERAL");
   error = parseTokenResponse(resp, &result);
   ASSERT_FALSE(error);
   EXPECT_TRUE(result["expires_in"].getInt() == 3700);

   // string-style expiry
   resp.setBody(R"__STR_LITERAL({
    "access_token": "x",
    "expires_in": "3700",
    "id_token": "y",
    "refresh_token": "z",
    "token_type": "Bearer"
})__STR_LITERAL");
   error = parseTokenResponse(resp, &result);
   ASSERT_FALSE(error);
   EXPECT_TRUE(result["expires_in"].getInt() == 3700);
}

TEST(OAuthUtilsTest, ErrorneousTokenResponsesGenerateErrors)
{
   http::Response resp;
   std::string authEndpoint;
   std::string tokenEndpoint;
   json::Object result;
   Error error;

   // No error_description (allowed under the spec).
   resp.setStatusCode(400);
   resp.setContentType("application/json");
   resp.setBody("{\"error\":\"invalid_request\"}");
   error = parseTokenResponse(resp, &result);
   ASSERT_TRUE(error);
   EXPECT_TRUE(error.getCode() == boost::system::errc::protocol_error);
   EXPECT_TRUE(error.getProperty("description") == "OAuth error: invalid_request");
   EXPECT_TRUE(error.getProperty("oauth2_error_code") == "invalid_request");
   EXPECT_TRUE(error.getProperty("oauth2_error_description") == "");
   EXPECT_TRUE(error.getProperty("oauth2_error_uri") == "");

   resp.setStatusCode(500);
   resp.setBody(R"__STR_LITERAL({
    "error": "server_error",
    "error_description": "The server encountered an unexpected error",
    "error_uri": "https://login.microsoftonline.com/error?code=500011"
})__STR_LITERAL");
   error = parseTokenResponse(resp, &result);
   ASSERT_TRUE(error);
   EXPECT_TRUE(error.getCode() == boost::system::errc::protocol_error);
   EXPECT_TRUE(error.getProperty("description") == "OAuth error: server_error");
   EXPECT_TRUE(error.getProperty("oauth2_error_code") == "server_error");
   EXPECT_TRUE(error.getProperty("oauth2_error_description") == "The server encountered an unexpected error");
   EXPECT_TRUE(error.getProperty("oauth2_error_uri") == "https://login.microsoftonline.com/error?code=500011");
}

TEST(OAuthUtilsTest, UnexpectedTokenResponsesGenerateErrors)
{
   http::Response resp;
   std::string authEndpoint;
   std::string tokenEndpoint;
   json::Object result;
   Error error;

   // Not JSON.
   resp.setStatusCode(200);
   resp.setContentType("text/html");
   error = parseTokenResponse(resp, &result);
   ASSERT_TRUE(error);
   EXPECT_TRUE(error.getCode() == boost::system::errc::protocol_error);
   EXPECT_TRUE(error.getProperty("description") == "Received non-JSON response from OAuth server with content type 'text/html' and status 200 (OK): ");

   // No body.
   resp.setStatusCode(200);
   resp.setContentType("application/json");
   error = parseTokenResponse(resp, &result);
   ASSERT_TRUE(error);

   // Not a body we recognise.
   resp.setStatusCode(200);
   resp.setContentType("application/json");
   resp.setBody("{}");
   error = parseTokenResponse(resp, &result);
   ASSERT_TRUE(error);
   EXPECT_TRUE(error.getCode() == boost::system::errc::protocol_error);
   EXPECT_TRUE(error.getProperty("description") == "Received unexpected access token response format from the OAuth server: {}");

   // Missing a required field (access_token, in this case).
   resp.setStatusCode(200);
   resp.setContentType("application/json");
   resp.setBody("{}");
   resp.setBody("{\"token_type\":\"Bearer\"}");
   error = parseTokenResponse(resp, &result);
   ASSERT_TRUE(error);
   EXPECT_TRUE(error.getCode() == boost::system::errc::protocol_error);
   EXPECT_TRUE(error.getProperty("description") == "Received unexpected access token response format from the OAuth server: {\"token_type\":\"Bearer\"}");

   // Not an error body we recognise.
   resp.setStatusCode(401);
   resp.setContentType("application/json");
   resp.setBody("{}");
   error = parseTokenResponse(resp, &result);
   ASSERT_TRUE(error);
   EXPECT_TRUE(error.getCode() == (int) json::JsonReadError::MISSING_MEMBER);
   EXPECT_TRUE(error.getProperty("description") == "Received unexpected error response format from the OAuth server: {}");
   EXPECT_TRUE(error.getMessage() == "Member error does not exist in the specified JSON object.");
}

} // namespace openid_auth
} // namespace server
} // namespace rstudio