/*
 * ServerOauthIntegrationsTests.cpp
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

#include <tests/vendor/catch.hpp>

#include <boost/filesystem.hpp>

#include <core/Database.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/json/JsonRpc.hpp>

#include "../admin_ui/ValidationErrors.hpp"
#include "OauthTestsHelpers.hpp"
#include "ServerOauthIntegrations.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace rstudio::server::test;
using namespace rstudio::server::admin_ui::config::workbench::oauth_integrations;

namespace rstudio::server::oauth_integrations::tests {

namespace {

boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
FilePath dbPath = FilePath(boost::filesystem::canonical(tempPath).string())
                      .completeChildPath("custom-oauth-test.sqlite");

} // namespace

TEST_CASE("Load and list valid integrations", "[oauth][integrations]")
{

   // This test has to go first because s_configLoaded is static
   SECTION("List integrations returns 404 if config not loaded")
   {
      auto [dbPath, conn] = setupTestDatabase();

      http::Request request;
      http::Response response;

      admin_ui::Config config;

      handleListOAuthIntegrations("test-user", config, request, &response, conn);

      REQUIRE(response.statusCode() == http::status::NotFound);

      cleanupTestDatabase(dbPath);
   }

   SECTION("Loading valid config and return integrations")
   {
      auto [dbPath, conn] = setupTestDatabase();

      admin_ui::Config config;
      auto& customIntegrations = config.workbench.oauthIntegrations.customOauth;
      auto sectionOne = createTestSection();
      customIntegrations.sections.push_back(sectionOne);
      auto sectionTwo = createTestSection("another-provider",
                                          "Another Provider",
                                          "another-client-id",
                                          "another-client-secret",
                                          "https://another.com/oauth/authorize",
                                          "https://another.com/oauth/token",
                                          {"email", "profile"});
      customIntegrations.sections.push_back(sectionTwo);

      handleLoadOAuthIntegrationsConfig(config, conn);

      http::Request request;
      http::Response response;

      handleListOAuthIntegrations("test-user", config, request, &response, conn);

      REQUIRE(response.statusCode() == http::status::Ok);
      json::Object responseObject;
      REQUIRE(!responseObject.parse(response.body()));

      REQUIRE(responseObject.hasMember("result"));
      auto result = responseObject["result"];
      REQUIRE(result.isBool());
      REQUIRE(result.getBool() == true);

      REQUIRE(responseObject.hasMember("providers"));
      auto providers = responseObject["providers"];
      REQUIRE(providers.isArray());

      auto providersArray = providers.getArray();
      REQUIRE(providersArray.getSize() == 1);

      auto customProvider = providersArray[0];
      REQUIRE(customProvider.isObject());
      auto customProviderObj = customProvider.getObject();
      REQUIRE(customProviderObj.hasMember("type"));
      REQUIRE(customProviderObj["type"].isString());
      CHECK(customProviderObj["type"].getString() == "custom");

      REQUIRE(customProviderObj.hasMember("integrations"));
      auto integrations = customProviderObj["integrations"];
      REQUIRE(integrations.isArray());
      auto integrationsArray = integrations.getArray();
      REQUIRE(integrationsArray.getSize() == 2);

      auto firstIntegration = integrationsArray[0];
      REQUIRE(firstIntegration.isObject());
      auto firstIntegrationObj = firstIntegration.getObject();
      REQUIRE(firstIntegrationObj.hasMember("type"));
      REQUIRE(firstIntegrationObj["type"].isString());
      CHECK(firstIntegrationObj["type"].getString() == "custom");
      REQUIRE(firstIntegrationObj.hasMember("name"));
      REQUIRE(firstIntegrationObj["name"].isString());
      CHECK(firstIntegrationObj["name"].getString() == "test-provider");
      REQUIRE(firstIntegrationObj.hasMember("display_name"));
      REQUIRE(firstIntegrationObj["display_name"].isString());
      CHECK(firstIntegrationObj["display_name"].getString() == "Test Provider");
      REQUIRE(firstIntegrationObj.hasMember("client_id"));
      REQUIRE(firstIntegrationObj["client_id"].isString());
      CHECK(firstIntegrationObj["client_id"].getString() == "test-client-id");
      REQUIRE(firstIntegrationObj.hasMember("issuer"));
      REQUIRE(firstIntegrationObj["issuer"].isString());
      CHECK(firstIntegrationObj["issuer"].getString() == "https://example.com/oauth");
      REQUIRE(firstIntegrationObj.hasMember("auth_url"));
      REQUIRE(firstIntegrationObj["auth_url"].isString());
      CHECK(firstIntegrationObj["auth_url"].getString() == "https://example.com/oauth/authorize");
      REQUIRE(firstIntegrationObj.hasMember("token_url"));
      REQUIRE(firstIntegrationObj["token_url"].isString());
      CHECK(firstIntegrationObj["token_url"].getString() == "https://example.com/oauth/token");
      REQUIRE(firstIntegrationObj.hasMember("scopes"));
      REQUIRE(firstIntegrationObj["scopes"].isArray());
      auto scopesArray = firstIntegrationObj["scopes"].getArray();
      REQUIRE(scopesArray.getSize() == 2);
      CHECK(scopesArray[0].isString());
      CHECK(scopesArray[0].getString() == "read");
      CHECK(scopesArray[1].isString());
      CHECK(scopesArray[1].getString() == "write");
      REQUIRE(firstIntegrationObj.hasMember("authenticated"));
      REQUIRE(firstIntegrationObj["authenticated"].isBool());
      CHECK(firstIntegrationObj["authenticated"].getBool() == false);

      auto secondIntegration = integrationsArray[1];
      REQUIRE(secondIntegration.isObject());
      auto secondIntegrationObj = secondIntegration.getObject();
      REQUIRE(secondIntegrationObj.hasMember("type"));
      REQUIRE(secondIntegrationObj["type"].isString());
      CHECK(secondIntegrationObj["type"].getString() == "custom");
      REQUIRE(secondIntegrationObj.hasMember("name"));
      REQUIRE(secondIntegrationObj["name"].isString());
      CHECK(secondIntegrationObj["name"].getString() == "another-provider");
      REQUIRE(secondIntegrationObj.hasMember("display_name"));
      REQUIRE(secondIntegrationObj["display_name"].isString());
      CHECK(secondIntegrationObj["display_name"].getString() == "Another Provider");
      REQUIRE(secondIntegrationObj.hasMember("client_id"));
      REQUIRE(secondIntegrationObj["client_id"].isString());
      CHECK(secondIntegrationObj["client_id"].getString() == "another-client-id");
      REQUIRE(secondIntegrationObj.hasMember("issuer"));
      REQUIRE(secondIntegrationObj["issuer"].isString());
      CHECK(secondIntegrationObj["issuer"].getString() == "https://another.com/oauth");
      REQUIRE(secondIntegrationObj.hasMember("auth_url"));
      REQUIRE(secondIntegrationObj["auth_url"].isString());
      CHECK(secondIntegrationObj["auth_url"].getString() == "https://another.com/oauth/authorize");
      REQUIRE(secondIntegrationObj.hasMember("token_url"));
      REQUIRE(secondIntegrationObj["token_url"].isString());
      CHECK(secondIntegrationObj["token_url"].getString() == "https://another.com/oauth/token");
      REQUIRE(secondIntegrationObj.hasMember("scopes"));
      REQUIRE(secondIntegrationObj["scopes"].isArray());
      auto secondScopesArray = secondIntegrationObj["scopes"].getArray();
      REQUIRE(secondScopesArray.getSize() == 2);
      CHECK(secondScopesArray[0].isString());
      CHECK(secondScopesArray[0].getString() == "email");
      CHECK(secondScopesArray[1].isString());
      CHECK(secondScopesArray[1].getString() == "profile");
      REQUIRE(secondIntegrationObj.hasMember("authenticated"));
      REQUIRE(secondIntegrationObj["authenticated"].isBool());
      CHECK(secondIntegrationObj["authenticated"].getBool() == false);

      cleanupTestDatabase(dbPath);
   }

   SECTION("Loading config with no custom integrations returns empty list")
   {
      auto [dbPath, conn] = setupTestDatabase();

      admin_ui::Config config;

      handleLoadOAuthIntegrationsConfig(config, conn);

      http::Request request;
      http::Response response;

      handleListOAuthIntegrations("test-user", config, request, &response, conn);

      REQUIRE(response.statusCode() == http::status::Ok);
      json::Object responseObject;
      REQUIRE(!responseObject.parse(response.body()));

      REQUIRE(responseObject.hasMember("result"));
      auto result = responseObject["result"];
      REQUIRE(result.isBool());
      REQUIRE(result.getBool() == true);

      cleanupTestDatabase(dbPath);
   }

   SECTION("Loading config with error returns the error")
   {
      auto [dbPath, conn] = setupTestDatabase();

      const auto configWithError = Unexpected(
          systemError(boost::system::errc::invalid_argument, "Config error", ERROR_LOCATION));
      handleLoadOAuthIntegrationsConfig(configWithError, conn);

      http::Request request;
      http::Response response;

      handleListOAuthIntegrations("test-user", configWithError, request, &response, conn);

      REQUIRE(response.statusCode() == http::status::Ok);
      json::Object responseObject;
      REQUIRE(!responseObject.parse(response.body()));
      REQUIRE(responseObject.hasMember("error"));
      auto error = responseObject["error"];
      REQUIRE(error.isObject());
      auto errorObj = error.getObject();
      REQUIRE(errorObj.hasMember("code"));
      REQUIRE(errorObj["code"].isInt());
      CHECK(errorObj["code"].getInt() == static_cast<int>(boost::system::errc::invalid_argument));
      REQUIRE(errorObj.hasMember("message"));
      REQUIRE(errorObj["message"].isString());
      CHECK(errorObj["message"].getString() ==
            "system error 22 (Invalid argument) [description: Config error]");

      cleanupTestDatabase(dbPath);
   }

   SECTION("Loading config with non-critical validation errors still registers integrations")
   {
      auto [dbPath, conn] = setupTestDatabase();

      admin_ui::Config config;
      auto& customIntegrations = config.workbench.oauthIntegrations.customOauth;
      auto sectionOne = createTestSection();
      customIntegrations.sections.push_back(sectionOne);

      // Add non-critical validation errors (Warning and Info level)
      admin_ui::validation::ValidationError warningError;
      warningError.level = admin_ui::validation::ValidationErrorLevel::Warning;
      warningError.error = systemError(boost::system::errc::invalid_argument,
                                       "Test warning error",
                                       ERROR_LOCATION);
      customIntegrations.validationErrors.push_back(warningError);

      admin_ui::validation::ValidationError infoError;
      infoError.level = admin_ui::validation::ValidationErrorLevel::Info;
      infoError.error = systemError(boost::system::errc::invalid_argument,
                                    "Test info error",
                                    ERROR_LOCATION);
      customIntegrations.validationErrors.push_back(infoError);

      // Verify that the config has validation errors but not critical ones
      REQUIRE(customIntegrations.hasValidationErrors());
      REQUIRE(!customIntegrations.hasCriticalValidationErrors());

      // Load the config - should succeed despite validation errors
      handleLoadOAuthIntegrationsConfig(config, conn);

      http::Request request;
      http::Response response;

      // List integrations - should return the integrations
      handleListOAuthIntegrations("test-user", config, request, &response, conn);

      REQUIRE(response.statusCode() == http::status::Ok);
      json::Object responseObject;
      REQUIRE(!responseObject.parse(response.body()));

      REQUIRE(responseObject.hasMember("result"));
      auto result = responseObject["result"];
      REQUIRE(result.isBool());
      REQUIRE(result.getBool() == true);

      REQUIRE(responseObject.hasMember("providers"));
      auto providers = responseObject["providers"];
      REQUIRE(providers.isArray());

      auto providersArray = providers.getArray();
      REQUIRE(providersArray.getSize() == 1);

      auto customProvider = providersArray[0];
      REQUIRE(customProvider.isObject());
      auto customProviderObj = customProvider.getObject();
      REQUIRE(customProviderObj.hasMember("integrations"));
      auto integrations = customProviderObj["integrations"];
      REQUIRE(integrations.isArray());
      auto integrationsArray = integrations.getArray();
      REQUIRE(integrationsArray.getSize() == 1);

      auto firstIntegration = integrationsArray[0];
      REQUIRE(firstIntegration.isObject());
      auto firstIntegrationObj = firstIntegration.getObject();
      REQUIRE(firstIntegrationObj.hasMember("name"));
      REQUIRE(firstIntegrationObj["name"].isString());
      CHECK(firstIntegrationObj["name"].getString() == "test-provider");

      cleanupTestDatabase(dbPath);
   }
}

} // namespace rstudio::server::oauth_integrations::tests
