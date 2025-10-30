/*
 * ServerOauthIntegrations.cpp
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

#include "ServerOauthIntegrations.hpp"

#include <boost/algorithm/string.hpp>
#include <core/http/URL.hpp>
#include <core/json/JsonRpc.hpp>
#include <server/gatekeeper/FeatureGating.hpp>
#include <server/session/ServerSessionRpc.hpp>

#include "CustomOauth.hpp"

#include "../admin_ui/AdminUi.hpp"
#include "../admin_ui/ValidationErrors.hpp"
#include "../openid_auth/OAuthUtils.hpp"
#include "../openid_auth/TokenStore.hpp"

using namespace rstudio::core;
using namespace rstudio::server::openid_auth;
using namespace rstudio::server::admin_ui::config::workbench::oauth_integrations;

namespace rstudio::server::oauth_integrations {

namespace {

// static variable indicating if the config has been loaded yet
static std::atomic<bool> s_configLoaded{false};

} // anonymous namespace

void handleListOAuthIntegrations(const std::string& username,
                                 const Result<admin_ui::Config>& configResult,
                                 const http::Request& request,
                                 http::Response* pResponse,
                                 boost::shared_ptr<database::IConnection> connection)
{
   json::JsonRpcResponse response;
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::DelegatedCredentials))
   {
      response.setResult(false);
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   if (!s_configLoaded.load())
   {
      pResponse->setStatusCode(http::status::NotFound);
      pResponse->setStatusMessage("Not Found");
      return;
   }

   if (!configResult)
   {
      const auto configError = configResult.error();
      json::Object errorResponse;
      errorResponse["code"] = configError.getCode();
      errorResponse["category"] = configError.getName();
      errorResponse["message"] = configError.getSummary();
      response.setResult(false);
      response.setField("error", errorResponse);
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   json::Array providersOut;

   // TODO check for Databricks and Snowflake here
   // https://github.com/rstudio/rstudio-pro/issues/9113
   auto& customIntegrations = configResult.value().workbench.oauthIntegrations.customOauth;

   if (customIntegrations.sections.size() > 0)
   {
      providersOut.push_back(customOauthToJson(username, customIntegrations, connection));
   }
   response.setField("providers", providersOut);
   response.setResult(true);
   json::setJsonRpcResponse(response, pResponse);
}

void handleLoadOAuthIntegrationsConfig(const Result<admin_ui::Config>& config,
                                       boost::shared_ptr<database::IConnection> connection)
{
   s_configLoaded.store(true);
   if (config)
   {
      LOG_DEBUG_MESSAGE("Loading OAuth Integrations configuration");
      auto& customIntegrations = config.value().workbench.oauthIntegrations.customOauth;
      if (customIntegrations.hasValidationErrors())
      {
         for (const auto& error : customIntegrations.validationErrors)
         {
            admin_ui::validation::logValidationError(error, "Custom OAuth Integrations configuration");
         }
      }
      if (customIntegrations.hasCriticalValidationErrors())
      {
         LOG_ERROR_MESSAGE("Custom OAuth Integrations are misconfigured, unable to load.");
         return;
      }
      setCustomOAuthIntegrations(customIntegrations.sections, connection);
   } else {
      LOG_WARNING_MESSAGE("Failed to load OAuth Integrations configuration. Configuration not available.");
   }
}

Error initialize()
{
   Error error = ensureOAuthClientUuids();
   if (error)
   {
      LOG_ERROR(error);
   }

   if (gatekeeper::isFeatureAllowed(core::gatekeeper::DelegatedCredentials))
   {
      LOG_DEBUG_MESSAGE("Initializing OAuth Integrations module");
      admin_ui::registerConfigCallback([](const Result<admin_ui::Config>& config)
                                       { handleLoadOAuthIntegrationsConfig(config); });
   }

   auto listOAuthIntegrations =
       [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      const auto& configResult = admin_ui::getConfig();
      handleListOAuthIntegrations(username, configResult, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   session_rpc::addHttpProxyHandler("/oauth_integrations", listOAuthIntegrations);

   return Success();
}

} // namespace rstudio::server::oauth_integrations
