/*
 * CustomOauth.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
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

#include "CustomOauth.hpp"

#include "../admin_ui/ValidationErrors.hpp"
#include "../openid_auth/OAuthUtils.hpp"
#include "../openid_auth/TokenStore.hpp"

using namespace rstudio::server::openid_auth;
using namespace rstudio::server::admin_ui::config::workbench::oauth_integrations;

namespace rstudio::server::oauth_integrations {

std::string calculateIssuerFromEndpoints(const std::string& authUrl, const std::string& tokenUrl)
{
   if (authUrl.empty() || tokenUrl.empty())
   {
      LOG_DEBUG_MESSAGE("Cannot calculate issuer: empty auth URL or token URL");
      return "";
   }

   http::URL authUrlParsed(authUrl);
   http::URL tokenUrlParsed(tokenUrl);

   if (!authUrlParsed.isValid() || !tokenUrlParsed.isValid())
   {
      LOG_WARNING_MESSAGE("Invalid URLs provided for issuer calculation - authUrl: '" + authUrl +
                          "', tokenUrl: '" + tokenUrl + "'");
      return "";
   }

   if (authUrlParsed.protocol() != tokenUrlParsed.protocol() ||
       authUrlParsed.host() != tokenUrlParsed.host())
   {
      LOG_DEBUG_MESSAGE("Auth and token URLs have different protocols or "
                        "hosts, using authorization url domain as issuer");
      return authUrlParsed.protocol() + "://" + authUrlParsed.host();
   }

   std::string authPath = authUrlParsed.path();
   std::string tokenPath = tokenUrlParsed.path();

   size_t authQueryPos = authPath.find('?');
   if (authQueryPos != std::string::npos)
      authPath = authPath.substr(0, authQueryPos);

   size_t tokenQueryPos = tokenPath.find('?');
   if (tokenQueryPos != std::string::npos)
      tokenPath = tokenPath.substr(0, tokenQueryPos);

   std::vector<std::string> authParts;
   std::vector<std::string> tokenParts;

   boost::split(authParts, authPath, boost::is_any_of("/"));
   boost::split(tokenParts, tokenPath, boost::is_any_of("/"));

   std::vector<std::string> commonParts;
   size_t minSize = std::min(authParts.size(), tokenParts.size());

   for (size_t i = 0; i < minSize; ++i)
   {
      if (authParts[i] == tokenParts[i])
         commonParts.push_back(authParts[i]);
      else
         break;
   }

   std::string commonPath;
   for (const auto& part : commonParts)
   {
      if (!part.empty())
         commonPath += "/" + part;
   }

   std::string issuer;
   if (commonPath.empty())
   {
      issuer = authUrlParsed.protocol() + "://" + authUrlParsed.host();
      LOG_DEBUG_MESSAGE("No common path found, using authUrl domain as issuer: " + issuer);
   }
   else
   {
      issuer = authUrlParsed.protocol() + "://" + authUrlParsed.host() + commonPath;
      LOG_DEBUG_MESSAGE("Common path found, calculated issuer: " + issuer);
   }

   return issuer;
}

json::Object customOauthToJson(const std::string& username,
                               const CustomOauth& customOauth,
                               boost::shared_ptr<database::IConnection> connection)
{
   json::Object customOauthProviderOut;
   if (customOauth.hasCriticalValidationErrors())
   {
      Error error = Error(admin_ui::validation::errc::Any,
                          "Custom OAuth configuration has validation errors. "
                          "Contact your administrator for help.",
                          ERROR_LOCATION);
      json::Object errorResponse;
      errorResponse["code"] = error.getCode();
      errorResponse["category"] = error.getName();
      errorResponse["message"] = error.getSummary();
      customOauthProviderOut["error"] = errorResponse;
      return customOauthProviderOut;
   }
   customOauthProviderOut["type"] = "custom";
   json::Array integrationsOut;
   for (const auto& integration : customOauth.sections)
   {
      json::Object integrationOut;

      // TODO get and set uid from database entry
      // https://github.com/rstudio/rstudio-pro/issues/9077
      // integrationOut["uid"] =

      integrationOut["type"] = "custom";

      integrationOut["name"] = integration.key;
      if (!integration.name.empty())
         integrationOut["display_name"] = integration.name;

      integrationOut["client_id"] = integration.clientId;
      integrationOut["auth_url"] = integration.authorizeUrl;
      integrationOut["token_url"] = integration.tokenUrl;
      if (!integration.scopes.empty())
      {
         json::Array scopesOut;
         for (const auto& scope : integration.scopes)
            scopesOut.push_back(json::Value(scope));
         integrationOut["scopes"] = scopesOut;
      }

      const auto issuer =
          calculateIssuerFromEndpoints(integration.authorizeUrl, integration.tokenUrl);

      if (issuer.empty())
      {
         LOG_ERROR_MESSAGE("Custom OAuth integration '" + integration.key +
                           "' does not have a valid issuer URL.");
      }
      integrationOut["issuer"] = issuer;

      integrationOut["authenticated"] = false;

      // TODO: Lookup via integration id instead for better accuracy
      // https://github.com/rstudio/rstudio-pro/issues/9077
      std::string scopes;
      std::string token, refreshToken;
      boost::posix_time::ptime expiry;
      bool exists = false;
      Error token_error = oauthToken(
          username, issuer, &scopes, &token, &refreshToken, &expiry, &exists, true, false, connection);
      if (token_error)
         LOG_ERROR(token_error);
      else
         integrationOut["authenticated"] = exists && expiry > boost::posix_time::second_clock::universal_time();

      if (integration.hasCriticalValidationErrors() || issuer.empty() || token_error)
      {
         Error error = Error(admin_ui::validation::errc::Any,
                             "Custom OAuth integration '" + integration.key +
                                 "' has validation errors. Contact your "
                                 "administrator for help.",
                             ERROR_LOCATION);
         json::Object errorOut;
         errorOut["code"] = error.getCode();
         errorOut["category"] = error.getName();
         errorOut["message"] = error.getSummary();
         integrationOut["error"] = errorOut;
      }

      integrationsOut.push_back(integrationOut);
   }
   customOauthProviderOut["integrations"] = integrationsOut;
   return customOauthProviderOut;
}

void setCustomOAuthIntegrations(const std::vector<custom_oauth::Section>& sections,
                                boost::shared_ptr<database::IConnection> connection)
{
   for (const auto& integration : sections)
   {
      if (integration.hasValidationErrors())
      {
         std::string context = "Custom OAuth Integration '" + integration.key + "'";
         for (const auto& error : integration.validationErrors)
         {
            admin_ui::validation::logValidationError(error, context);
         }
      }
      if (integration.hasCriticalValidationErrors())
      {
         LOG_ERROR_MESSAGE("Custom OAuth Integration '" + integration.key +
                           "' has critical validation errors, skipping.");
         continue;
      }

      std::string issuer =
          calculateIssuerFromEndpoints(integration.authorizeUrl, integration.tokenUrl);

      if (issuer.empty())
      {
         LOG_ERROR_MESSAGE("Custom OAuth Integration '" + integration.key +
                           "' has invalid auth/token URLs, skipping.");
         continue;
      }

      LOG_INFO_MESSAGE("Registering Custom OAuth Integration '" + integration.key +
                       "' with issuer: " + issuer);

      Error error = registerOAuthClient(issuer,
                                        integration.tokenUrl,
                                        integration.clientId,
                                        integration.clientSecret,
                                        integration.tokenEndpointAuthMethod,
                                        connection);

      if (error)
      {
         LOG_ERROR_MESSAGE("Failed to register OAuth client for '" + integration.key +
                           "': " + error.getSummary());
      }
      else
      {
         LOG_DEBUG_MESSAGE("Successfully registered OAuth client for '" + integration.key + "'");
      }
   }
}

} // namespace rstudio::server::oauth_integrations
