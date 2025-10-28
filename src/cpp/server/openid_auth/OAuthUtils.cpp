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

#include <shared_core/system/Crypto.hpp>
#include <core/http/URL.hpp>
#include <core/http/TcpIpBlockingClientSsl.hpp>

#include "OAuthUtils.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace openid_auth {

namespace {
Error validateExpiryFromTokenResult(json::Object& result)
{
   if (result.hasMember("expires_in"))
   {
      json::Value expiresValue = result["expires_in"];

      if (expiresValue.isInt())
      {
         return Success();
      }
      else if (expiresValue.isString())
      {
         const auto expires_in = safe_convert::stringTo<int>(expiresValue.getString(), 0);
         expiresValue = expires_in;
         return Success();
      }
      else
      {
         return systemError(boost::system::errc::protocol_error,
                            "Unexpected type for field expires_in"
                                ", expected int or string",
                            ERROR_LOCATION);
      }
   }
   // An empty expires_in should be handled by the caller
   return Success();
}

} // anonymous namespace

Error discoverTokenEndpoints(const std::string& issuer,
                          std::string* pOutAuthUrl,
                          std::string* pOutTokenUrl)
{
   if (issuer.empty())
   {
      return systemError(boost::system::errc::protocol_error,
                         "Issuer cannot be empty",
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

   // Might be a redirect, so follow it.
   if (response.statusCode() == http::status::MovedPermanently ||
       response.statusCode() == http::status::MovedTemporarily)
   {
      std::string redirectUrl = response.headerValue("Location");
      if(redirectUrl.empty())
      {
         return systemError(boost::system::errc::protocol_error,
                            "OpenID Connect issuer discovery request failed: " +
                            response.statusMessage(),
                            ERROR_LOCATION);
      }

      url = http::URL(redirectUrl);
      request.setHost(url.host());
      request.setUri(redirectUrl);
      
      error = http::sendSslRequest(url.host(), "443", true, request, &response);
      if (error)
      {
         return error;
      }
   }

   return parseDiscoverTokenEndpointResponse(response, pOutAuthUrl, pOutTokenUrl);
}

Error parseDiscoverTokenEndpointResponse(const http::Response& response,
                                         std::string* pOutAuthUrl,
                                         std::string* pOutTokenUrl)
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
   
   if (pOutTokenUrl) {
      if (!result.hasMember("token_endpoint") ||
          !result["token_endpoint"].isString())
      {
         return systemError(
             boost::system::errc::protocol_error,
             "Unexpected OpenID Connect issuer discovery metadata format, missing member token_endpoint",
             ERROR_LOCATION);
      }
      *pOutTokenUrl = result["token_endpoint"].getString();
   }

   if (pOutAuthUrl)
   {
      if (!result.hasMember("authorization_endpoint") ||
          !result["authorization_endpoint"].isString())
      {
         return systemError(
             boost::system::errc::protocol_error,
             "Unexpected OpenID Connect issuer discovery metadata format, missing member authorization_endpoint",
             ERROR_LOCATION);
      }
      *pOutAuthUrl = result["authorization_endpoint"].getString();
   }

   return Success();
}

Error requestUpdatedToken(const std::string& endpoint,
                          const std::string& clientId,
                          const std::string& clientSecret,
                          const TokenEndpointAuthMethod tokenEndpointAuthMethod,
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

   if (!clientSecret.empty() && tokenEndpointAuthMethod == TokenEndpointAuthMethod::ClientSecretBasic)
   {
      const std::string creds = clientId + ":" + clientSecret;
      std::string encoded;
      Error error = system::crypto::base64Encode(
         reinterpret_cast<const unsigned char*>(creds.c_str()), creds.length(),
         encoded);
      if (error)
      {
         return error;
      }
      request.setHeader("Authorization", "Basic " + encoded);
   }

   std::string form = "grant_type=refresh_token&refresh_token=" +
                      // Note: Snowflake refresh tokens (and possibly others)
                      // are not URL-safe and need to be URL-encoded.
                      http::util::urlEncode(refreshToken);
   if (tokenEndpointAuthMethod == TokenEndpointAuthMethod::ClientSecretPost || clientSecret.empty())
   {
      form += "&client_id=" + http::util::urlEncode(clientId);
      if (!clientSecret.empty())
         form += "&client_secret=" + http::util::urlEncode(clientSecret);
   }
   if (!scope.empty())
   {
      // Note: Interestingly, Azure seems to accept both URL-encoded and
      // unencoded scopes when retrieving delegated tokens. But URL-encoding is
      // the correct thing HTTP-wise, so we do it.
      form += "&scope=" + http::util::urlEncode(scope);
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
                           const TokenEndpointAuthMethod tokenEndpointAuthMethod,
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

   if (!clientSecret.empty() && tokenEndpointAuthMethod == TokenEndpointAuthMethod::ClientSecretBasic)
   {
      const std::string creds = clientId + ":" + clientSecret;
      std::string encoded;
      Error error = system::crypto::base64Encode(
         reinterpret_cast<const unsigned char*>(creds.c_str()), creds.length(),
         encoded);
      if (error)
      {
         return error;
      }
      request.setHeader("Authorization", "Basic " + encoded);
   }

   std::string form = "grant_type=authorization_code&code=" + code +
      "&code_verifier=" + codeVerifier;
   if (tokenEndpointAuthMethod == TokenEndpointAuthMethod::ClientSecretPost || clientSecret.empty())
   {
      form += "&client_id=" + http::util::urlEncode(clientId);
      if (!clientSecret.empty())
         form += "&client_secret=" + http::util::urlEncode(clientSecret);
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
                         "Received non-JSON response from OAuth server with "
                         "content type '" + response.contentType() +
                         "' and status " +
                         std::to_string(response.statusCode()) + " (" +
                         response.statusMessage() + "): " + response.body(),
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

   // See https://www.rfc-editor.org/rfc/rfc6749#section-5.1
   if (!result.hasMember("access_token") || !result.hasMember("token_type"))
   {
      return systemError(boost::system::errc::protocol_error,
                         "Received unexpected access token response format from the OAuth server: " +
                         response.body(),
                         ERROR_LOCATION);
   }

   error = validateExpiryFromTokenResult(result);
   if (error)
      return error;

   *pResult = result;
   return Success();
}

} // namespace openid_auth
} // namespace server
} // namespace rstudio
