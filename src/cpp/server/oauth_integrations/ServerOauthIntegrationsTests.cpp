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

#include <gtest/gtest.h>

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

// This test has to go first because s_configLoaded is static
TEST(LoadAndListValidIntegrations, ListIntegrationsReturns404IfConfigNotLoaded)
{
      auto [dbPath, conn] = setupTestDatabase();

      http::Request request;
      http::Response response;

      admin_ui::Config config;

      handleListOAuthIntegrations("test-user", config, request, &response, conn);

      ASSERT_EQ(response.statusCode(), http::status::NotFound);

      cleanupTestDatabase(dbPath);
}

TEST(LoadAndListValidIntegrations, LoadingValidConfigAndReturnIntegrations)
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

      ASSERT_EQ(response.statusCode(), http::status::Ok);
      json::Object responseObject;
      ASSERT_FALSE(responseObject.parse(response.body()));

      ASSERT_TRUE(responseObject.hasMember("result"));
      auto result = responseObject["result"];
      ASSERT_TRUE(result.isBool());
      ASSERT_TRUE(result.getBool());

      ASSERT_TRUE(responseObject.hasMember("providers"));
      auto providers = responseObject["providers"];
      ASSERT_TRUE(providers.isArray());

      auto providersArray = providers.getArray();
      ASSERT_TRUE(providersArray.getSize() == 1);

      auto customProvider = providersArray[0];
      ASSERT_TRUE(customProvider.isObject());
      auto customProviderObj = customProvider.getObject();
      ASSERT_TRUE(customProviderObj.hasMember("type"));
      ASSERT_TRUE(customProviderObj["type"].isString());
      EXPECT_EQ(customProviderObj["type"].getString(), "custom");

      ASSERT_TRUE(customProviderObj.hasMember("integrations"));
      auto integrations = customProviderObj["integrations"];
      ASSERT_TRUE(integrations.isArray());
      auto integrationsArray = integrations.getArray();
      ASSERT_TRUE(integrationsArray.getSize() == 2);

      auto firstIntegration = integrationsArray[0];
      ASSERT_TRUE(firstIntegration.isObject());
      auto firstIntegrationObj = firstIntegration.getObject();
      ASSERT_TRUE(firstIntegrationObj.hasMember("type"));
      ASSERT_TRUE(firstIntegrationObj["type"].isString());
      EXPECT_EQ(firstIntegrationObj["type"].getString(), "custom");
      ASSERT_TRUE(firstIntegrationObj.hasMember("name"));
      ASSERT_TRUE(firstIntegrationObj["name"].isString());
      EXPECT_EQ(firstIntegrationObj["name"].getString(), "test-provider");
      ASSERT_TRUE(firstIntegrationObj.hasMember("display_name"));
      ASSERT_TRUE(firstIntegrationObj["display_name"].isString());
      EXPECT_EQ(firstIntegrationObj["display_name"].getString(), "Test Provider");
      ASSERT_TRUE(firstIntegrationObj.hasMember("client_id"));
      ASSERT_TRUE(firstIntegrationObj["client_id"].isString());
      EXPECT_EQ(firstIntegrationObj["client_id"].getString(), "test-client-id");
      ASSERT_TRUE(firstIntegrationObj.hasMember("issuer"));
      ASSERT_TRUE(firstIntegrationObj["issuer"].isString());
      EXPECT_EQ(firstIntegrationObj["issuer"].getString(), "https://example.com/oauth");
      ASSERT_TRUE(firstIntegrationObj.hasMember("auth_url"));
      ASSERT_TRUE(firstIntegrationObj["auth_url"].isString());
      EXPECT_EQ(firstIntegrationObj["auth_url"].getString(), "https://example.com/oauth/authorize");
      ASSERT_TRUE(firstIntegrationObj.hasMember("token_url"));
      ASSERT_TRUE(firstIntegrationObj["token_url"].isString());
      EXPECT_EQ(firstIntegrationObj["token_url"].getString(), "https://example.com/oauth/token");
      ASSERT_TRUE(firstIntegrationObj.hasMember("scopes"));
      ASSERT_TRUE(firstIntegrationObj["scopes"].isArray());
      auto scopesArray = firstIntegrationObj["scopes"].getArray();
      ASSERT_TRUE(scopesArray.getSize() == 2);
      EXPECT_TRUE(scopesArray[0].isString());
      EXPECT_EQ(scopesArray[0].getString(), "read");
      EXPECT_TRUE(scopesArray[1].isString());
      EXPECT_EQ(scopesArray[1].getString(), "write");
      ASSERT_TRUE(firstIntegrationObj.hasMember("authenticated"));
      ASSERT_TRUE(firstIntegrationObj["authenticated"].isBool());
      EXPECT_FALSE(firstIntegrationObj["authenticated"].getBool());

      auto secondIntegration = integrationsArray[1];
      ASSERT_TRUE(secondIntegration.isObject());
      auto secondIntegrationObj = secondIntegration.getObject();
      ASSERT_TRUE(secondIntegrationObj.hasMember("type"));
      ASSERT_TRUE(secondIntegrationObj["type"].isString());
      EXPECT_EQ(secondIntegrationObj["type"].getString(), "custom");
      ASSERT_TRUE(secondIntegrationObj.hasMember("name"));
      ASSERT_TRUE(secondIntegrationObj["name"].isString());
      EXPECT_EQ(secondIntegrationObj["name"].getString(), "another-provider");
      ASSERT_TRUE(secondIntegrationObj.hasMember("display_name"));
      ASSERT_TRUE(secondIntegrationObj["display_name"].isString());
      EXPECT_EQ(secondIntegrationObj["display_name"].getString(), "Another Provider");
      ASSERT_TRUE(secondIntegrationObj.hasMember("client_id"));
      ASSERT_TRUE(secondIntegrationObj["client_id"].isString());
      EXPECT_EQ(secondIntegrationObj["client_id"].getString(), "another-client-id");
      ASSERT_TRUE(secondIntegrationObj.hasMember("issuer"));
      ASSERT_TRUE(secondIntegrationObj["issuer"].isString());
      EXPECT_EQ(secondIntegrationObj["issuer"].getString(), "https://another.com/oauth");
      ASSERT_TRUE(secondIntegrationObj.hasMember("auth_url"));
      ASSERT_TRUE(secondIntegrationObj["auth_url"].isString());
      EXPECT_EQ(secondIntegrationObj["auth_url"].getString(), "https://another.com/oauth/authorize");
      ASSERT_TRUE(secondIntegrationObj.hasMember("token_url"));
      ASSERT_TRUE(secondIntegrationObj["token_url"].isString());
      EXPECT_EQ(secondIntegrationObj["token_url"].getString(), "https://another.com/oauth/token");
      ASSERT_TRUE(secondIntegrationObj.hasMember("scopes"));
      ASSERT_TRUE(secondIntegrationObj["scopes"].isArray());
      auto secondScopesArray = secondIntegrationObj["scopes"].getArray();
      ASSERT_TRUE(secondScopesArray.getSize() == 2);
      EXPECT_TRUE(secondScopesArray[0].isString());
      EXPECT_EQ(secondScopesArray[0].getString(), "email");
      EXPECT_TRUE(secondScopesArray[1].isString());
      EXPECT_EQ(secondScopesArray[1].getString(), "profile");
      ASSERT_TRUE(secondIntegrationObj.hasMember("authenticated"));
      ASSERT_TRUE(secondIntegrationObj["authenticated"].isBool());
      EXPECT_FALSE(secondIntegrationObj["authenticated"].getBool());

      cleanupTestDatabase(dbPath);
}

TEST(LoadAndListValidIntegrations, LoadingConfigWithNoCustomIntegrationsReturnsEmptyList)
{
      auto [dbPath, conn] = setupTestDatabase();

      admin_ui::Config config;

      handleLoadOAuthIntegrationsConfig(config, conn);

      http::Request request;
      http::Response response;

      handleListOAuthIntegrations("test-user", config, request, &response, conn);

      ASSERT_EQ(response.statusCode(), http::status::Ok);
      json::Object responseObject;
      ASSERT_FALSE(responseObject.parse(response.body()));

      ASSERT_TRUE(responseObject.hasMember("result"));
      auto result = responseObject["result"];
      ASSERT_TRUE(result.isBool());
      ASSERT_TRUE(result.getBool());

      cleanupTestDatabase(dbPath);
}

TEST(LoadAndListValidIntegrations, LoadingConfigWithErrorReturnsTheError)
{
      auto [dbPath, conn] = setupTestDatabase();

      const auto configWithError = Unexpected(
          systemError(boost::system::errc::invalid_argument, "Config error", ERROR_LOCATION));
      handleLoadOAuthIntegrationsConfig(configWithError, conn);

      http::Request request;
      http::Response response;

      handleListOAuthIntegrations("test-user", configWithError, request, &response, conn);

      ASSERT_EQ(response.statusCode(), http::status::Ok);
      json::Object responseObject;
      ASSERT_FALSE(responseObject.parse(response.body()));
      ASSERT_TRUE(responseObject.hasMember("error"));
      auto error = responseObject["error"];
      ASSERT_TRUE(error.isObject());
      auto errorObj = error.getObject();
      ASSERT_TRUE(errorObj.hasMember("code"));
      ASSERT_TRUE(errorObj["code"].isInt());
      EXPECT_EQ(errorObj["code"].getInt(), static_cast<int>(boost::system::errc::invalid_argument));
      ASSERT_TRUE(errorObj.hasMember("message"));
      ASSERT_TRUE(errorObj["message"].isString());
      EXPECT_EQ(errorObj["message"].getString(),
            "system error 22 (Invalid argument) [description: Config error]");

      cleanupTestDatabase(dbPath);
}

TEST(LoadAndListValidIntegrations, LoadingConfigWithNonCriticalValidationErrorsStillRegistersIntegrations)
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
      ASSERT_TRUE(customIntegrations.hasValidationErrors());
      ASSERT_FALSE(customIntegrations.hasCriticalValidationErrors());

      // Load the config - should succeed despite validation errors
      handleLoadOAuthIntegrationsConfig(config, conn);

      http::Request request;
      http::Response response;

      // List integrations - should return the integrations
      handleListOAuthIntegrations("test-user", config, request, &response, conn);

      ASSERT_EQ(response.statusCode(), http::status::Ok);
      json::Object responseObject;
      ASSERT_FALSE(responseObject.parse(response.body()));

      ASSERT_TRUE(responseObject.hasMember("result"));
      auto result = responseObject["result"];
      ASSERT_TRUE(result.isBool());
      ASSERT_TRUE(result.getBool());

      ASSERT_TRUE(responseObject.hasMember("providers"));
      auto providers = responseObject["providers"];
      ASSERT_TRUE(providers.isArray());

      auto providersArray = providers.getArray();
      ASSERT_TRUE(providersArray.getSize() == 1);

      auto customProvider = providersArray[0];
      ASSERT_TRUE(customProvider.isObject());
      auto customProviderObj = customProvider.getObject();
      ASSERT_TRUE(customProviderObj.hasMember("integrations"));
      auto integrations = customProviderObj["integrations"];
      ASSERT_TRUE(integrations.isArray());
      auto integrationsArray = integrations.getArray();
      ASSERT_TRUE(integrationsArray.getSize() == 1);

      auto firstIntegration = integrationsArray[0];
      ASSERT_TRUE(firstIntegration.isObject());
      auto firstIntegrationObj = firstIntegration.getObject();
      ASSERT_TRUE(firstIntegrationObj.hasMember("name"));
      ASSERT_TRUE(firstIntegrationObj["name"].isString());
      EXPECT_EQ(firstIntegrationObj["name"].getString(), "test-provider");

      cleanupTestDatabase(dbPath);
}

} // namespace rstudio::server::oauth_integrations::tests
