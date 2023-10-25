/*
 * OAuthUtils.cpp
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

#include <core/http/URL.hpp>
#include <core/http/TcpIpBlockingClientSsl.hpp>

#include "OAuthUtils.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace openid_auth {

Error discoverTokenEndpoint(const std::string& issuer, std::string* pOutEndpoint)
{
   if (issuer.empty())
   {
      return systemError(boost::system::errc::protocol_error,
                         "Token refresh requires configuring auth-openid-issuer",
                         ERROR_LOCATION);
   }

   std::string wellKnownUrl = issuer + "/.well-known/openid-configuration";
   http::URL url(wellKnownUrl);
   http::Request request;
   request.setHost(url.host());
   request.setUri(wellKnownUrl);
   request.setMethod("GET");
   request.setHeader("Accept", "application/json");
   http::Response response;
   Error error = http::sendSslRequest(url.host(), "443", true, request, &response);
   if (error)
   {
      return error;
   }

   return parseDiscoverTokenEndpointResponse(response, pOutEndpoint);
}

Error parseDiscoverTokenEndpointResponse(const http::Response& response,
                                         std::string* pOutEndpoint)
{
   if (response.statusCode() != http::status::Ok)
   {
      return systemError(boost::system::errc::protocol_error,
                         "OpenID Connect issuer discovery request failed: " +
                         response.statusMessage(),
                         ERROR_LOCATION);
   }

   if (response.contentType().find("application/json") == std::string::npos)
   {
      return systemError(boost::system::errc::protocol_error,
                         "Received non-JSON response from OpenID Connect issuer: " +
                         response.contentType(),
                         ERROR_LOCATION);
   }

   json::Object result;
   Error error = result.parse(response.body());
   if (error)
   {
      error.addProperty("description", "Received malformed JSON response from "
                        "OpenID Connect issuer");
      return error;
   }

   if (!result.hasMember("token_endpoint") || !result["token_endpoint"].isString())
   {
      return systemError(boost::system::errc::protocol_error,
                         "Unexpected OpenID Connect issuer discovery metadata format",
                         ERROR_LOCATION);
   }

   *pOutEndpoint = result["token_endpoint"].getString();
   return Success();
}

Error requestUpdatedToken(const std::string& endpoint,
                          const std::string& clientId,
                          const std::string& clientSecret,
                          const std::string& refreshToken,
                          json::Object* pResult,
                          const std::string& scope)
{
   http::URL url(endpoint);
   http::Request request;
   request.setHost(url.host());
   request.setUri(endpoint);
   request.setMethod("POST");
   request.setHeader("Accept", "application/json");
   request.setContentType("application/x-www-form-urlencoded");

   std::string form = "grant_type=refresh_token&refresh_token=" + refreshToken +
      "&client_id=" + clientId + "&client_secret=" + clientSecret;
   if (!scope.empty())
   {
      form += "&scope=" + scope;
   }
   request.setBody(form);

   http::Response response;
   Error error = http::sendSslRequest(url.host(), "443", true, request, &response);
   if (error)
   {
      return error;
   }

   return parseTokenResponse(response, pResult);
}

Error exchangeCodeForToken(const std::string& endpoint,
                           const std::string& clientId,
                           const std::string& clientSecret,
                           const std::string& redirectUri,
                           const std::string& code,
                           const std::string& codeVerifier,
                           json::Object* pResult)
{
   http::URL url(endpoint);
   http::Request request;
   request.setHost(url.host());
   request.setUri(endpoint);
   request.setMethod("POST");
   request.setHeader("Accept", "application/json");
   request.setContentType("application/x-www-form-urlencoded");

   std::string form = "grant_type=authorization_code&code=" + code +
      "&code_verifier=" + codeVerifier + "&client_id=" + clientId;
   if (!clientSecret.empty())
   {
      form += "&client_secret=" + clientSecret;
   }
   if (!redirectUri.empty())
   {
      form += "&redirect_uri=" + redirectUri;
   }
   request.setBody(form);

   http::Response response;
   Error error = http::sendSslRequest(url.host(), "443", true, request, &response);
   if (error)
   {
      return error;
   }

   return parseTokenResponse(response, pResult);
}

Error parseTokenResponse(const http::Response& response, json::Object* pResult)
{
   if (response.contentType().find("application/json") == std::string::npos)
   {
      return systemError(boost::system::errc::protocol_error,
                         "Received non-JSON response from OAuth server: " +
                         response.contentType(),
                         ERROR_LOCATION);
   }

   json::Object result;
   Error error = result.parse(response.body());
   if (error)
   {
      error.addProperty("description", "Received malformed JSON response from "
                        "OAuth server: " + response.body());
      return error;
   }

   if (response.statusCode() != http::status::Ok)
   {
      // Only error is required under the spec; error_description and error_uri
      // are optional.

      std::string errorCode;
      error = json::readObject(result, "error", errorCode);
      if (error)
      {
         error.addProperty("description",
                           "Received unexpected error response format from the OAuth server: " +
                           response.body());
         return error;
      }

      boost::optional<std::string> errorDescription;
      error = json::readObject(result, "error_description", errorDescription);
      if (error)
      {
         error.addProperty("description",
                           "Received unexpected error response format from the OAuth server: " +
                           response.body());
         return error;
      }

      boost::optional<std::string> errorUri;
      error = json::readObject(result, "error_uri", errorUri);
      if (error)
      {
         error.addProperty("description",
                           "Received unexpected error response format from the OAuth server: " +
                           response.body());
         return error;
      }

      // Add the OAuth2 error metadata for better logging & so it can be
      // consumed downstream.
      error = systemError(boost::system::errc::protocol_error,
                          "OAuth error: " + errorCode, ERROR_LOCATION);
      error.addProperty("oauth2_error_code", errorCode);
      error.addProperty("oauth2_error_description",
                        errorDescription ? errorDescription.get() : "");
      error.addProperty("oauth2_error_uri", errorUri ? errorUri.get() : "");

      return error;
   }

   // These should all be present given that we're refreshing. See
   // https://openid.net/specs/openid-connect-core-1_0.html#TokenResponse and
   // https://www.rfc-editor.org/rfc/rfc6749#section-5.1
   if (!result.hasMember("id_token") || !result.hasMember("refresh_token") ||
       !result.hasMember("expires_in"))
   {
      return systemError(boost::system::errc::protocol_error,
                         "Received unexpected access token response format from the OAuth server: " +
                         response.body(),
                         ERROR_LOCATION);
   }

   *pResult = result;
   return Success();
}

} // namespace openid_auth
} // namespace server
} // namespace rstudio
