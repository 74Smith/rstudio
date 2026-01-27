/*
 * CustomOauthTests.cpp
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
#include <core/DateTime.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/system/System.hpp>

#include "../admin_ui/ValidationErrors.hpp"
#include "../openid_auth/TokenStore.hpp"

#include "CustomOauth.hpp"
#include "OauthTestsHelpers.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace rstudio::server::openid_auth;
using namespace rstudio::server::oauth_integrations;
using namespace rstudio::server::test;
using namespace rstudio::server::admin_ui;
using namespace rstudio::server::admin_ui::config::workbench::oauth_integrations;

namespace rstudio::server::oauth_integrations::tests {

namespace {

// Helper function to create a test CustomOauth with sections
CustomOauth createTestCustomOauth(const std::vector<custom_oauth::Section>& sections = {})
{
   CustomOauth customOauth;
   customOauth.key = "custom-oauth";
   customOauth.sections = sections;
   return customOauth;
}

} // anonymous namespace

TEST_CASE("calculateIssuerFromEndpoints", "[oauth][issuer]")
{
   SECTION("Returns empty string for empty inputs")
   {
      CHECK(calculateIssuerFromEndpoints("", "") == "");
      CHECK(calculateIssuerFromEndpoints("https://example.com/auth", "") == "");
      CHECK(calculateIssuerFromEndpoints("", "https://example.com/token") == "");
   }

   SECTION("Returns empty string for invalid URLs")
   {
      CHECK(calculateIssuerFromEndpoints("not-a-url", "also-not-a-url") == "");
      CHECK(calculateIssuerFromEndpoints("https://example.com/auth", "not-a-url") == "");
      CHECK(calculateIssuerFromEndpoints("not-a-url", "https://example.com/token") == "");
   }

   SECTION("Returns domain for different protocols")
   {
      std::string authUrl = "https://example.com/oauth/authorize";
      std::string tokenUrl = "http://example.com/oauth/token";
      std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
      CHECK(result == "https://example.com");
   }

   SECTION("Returns domain for different hosts")
   {
      std::string authUrl = "https://auth.example.com/oauth/authorize";
      std::string tokenUrl = "https://token.example.com/oauth/token";
      std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
      CHECK(result == "https://auth.example.com");
   }

   SECTION("Calculates common path for same domain")
   {
      SECTION("Basic common path")
      {
         std::string authUrl = "https://example.com/oauth/v1/authorize";
         std::string tokenUrl = "https://example.com/oauth/v1/token";
         std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
         CHECK(result == "https://example.com/oauth/v1");
      }

      SECTION("Root level common path")
      {
         std::string authUrl = "https://example.com/oauth/authorize";
         std::string tokenUrl = "https://example.com/oauth/token";
         std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
         CHECK(result == "https://example.com/oauth");
      }

      SECTION("No common path beyond root")
      {
         std::string authUrl = "https://example.com/auth/authorize";
         std::string tokenUrl = "https://example.com/token/access";
         std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
         CHECK(result == "https://example.com");
      }

      SECTION("Deep common path")
      {
         std::string authUrl = "https://example.com/api/v2/oauth/authorize";
         std::string tokenUrl = "https://example.com/api/v2/oauth/token";
         std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
         CHECK(result == "https://example.com/api/v2/oauth");
      }
   }

   SECTION("Handles URLs with query parameters")
   {
      std::string authUrl = "https://example.com/oauth/authorize?response_type=code";
      std::string tokenUrl = "https://example.com/oauth/token?grant_type=authorization_code";
      std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
      CHECK(result == "https://example.com/oauth");
   }

   SECTION("Handles URLs with fragments")
   {
      std::string authUrl = "https://example.com/oauth/authorize#section1";
      std::string tokenUrl = "https://example.com/oauth/token#section2";
      std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
      CHECK(result == "https://example.com/oauth");
   }

   SECTION("Real-world examples")
   {
      SECTION("GitHub OAuth")
      {
         std::string authUrl = "https://github.com/login/oauth/authorize";
         std::string tokenUrl = "https://github.com/login/oauth/access_token";
         std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
         CHECK(result == "https://github.com/login/oauth");
      }

      SECTION("Google OAuth")
      {
         std::string authUrl = "https://accounts.google.com/o/oauth2/v2/auth";
         std::string tokenUrl = "https://oauth2.googleapis.com/token";
         std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
         CHECK(result == "https://accounts.google.com");
      }

      SECTION("Azure AD")
      {
         std::string authUrl = "https://login.microsoftonline.com/tenant/oauth2/v2.0/authorize";
         std::string tokenUrl = "https://login.microsoftonline.com/tenant/oauth2/v2.0/token";
         std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
         CHECK(result == "https://login.microsoftonline.com/tenant/oauth2/v2.0");
      }
   }
}

TEST_CASE("customOauthToJson", "[oauth][json]")
{
   // Setup database connection for tests
   auto [dbPath, connection] = setupTestDatabase();

   // Insert a test user
   connection->executeStr("INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
                          "VALUES ('testuser@example.com', 'testuser', '2025-01-01T12:00:00Z')");

   SECTION("Returns error for CustomOauth with validation errors")
   {
      CustomOauth customOauth = createTestCustomOauth();
      Error simulatedError(validation::errc::Any, "Simulated validation error", ERROR_LOCATION);
      validation::ValidationError validationError{validation::ValidationErrorLevel::Error,
                                                  simulatedError};
      customOauth.validationErrors.push_back(validationError);

      json::Object result = customOauthToJson("testuser", customOauth, connection);
      const auto resultString = result.write();

      REQUIRE(result.hasMember("error"));
      json::Object errorResult = result["error"].getObject();
      REQUIRE(errorResult.hasMember("code"));
      CHECK(errorResult["code"].getInt() == 1); // ValidationErrorsCategory error
      REQUIRE(errorResult.hasMember("category"));
      CHECK(errorResult["category"].getString() == "ValidationErrorsCategory");
      REQUIRE(errorResult.hasMember("message"));
      CHECK(errorResult["message"].getString().find("validation errors") != std::string::npos);
   }

   SECTION("Returns valid JSON for good configuration")
   {
      custom_oauth::Section section = createTestSection();
      CustomOauth customOauth = createTestCustomOauth({section});

      json::Object result = customOauthToJson("testuser", customOauth, connection);

      CHECK(result["type"].getString() == "custom");
      REQUIRE(result.hasMember("integrations"));
      REQUIRE(result["integrations"].isArray());

      json::Array integrations = result["integrations"].getArray();
      REQUIRE(integrations.getSize() == 1);

      json::Object integration = integrations[0].getObject();
      CHECK(integration["type"].getString() == "custom");
      CHECK(integration["name"].getString() == "test-provider");
      CHECK(integration["display_name"].getString() == "Test Provider");
      CHECK(integration["client_id"].getString() == "test-client-id");
      CHECK(integration["auth_url"].getString() == "https://example.com/oauth/authorize");
      CHECK(integration["token_url"].getString() == "https://example.com/oauth/token");
      CHECK(integration["issuer"].getString() == "https://example.com/oauth");
      CHECK(integration["authenticated"].getBool() == false);

      REQUIRE(integration.hasMember("scopes"));
      REQUIRE(integration["scopes"].isArray());
      json::Array scopes = integration["scopes"].getArray();
      REQUIRE(scopes.getSize() == 2);
      CHECK(scopes[0].getString() == "read");
      CHECK(scopes[1].getString() == "write");
   }

   SECTION("Handles integration without display name")
   {
      custom_oauth::Section section =
          createTestSection("test-key", "", "client-id", "client-secret");
      CustomOauth customOauth = createTestCustomOauth({section});
      openid_auth::registerOAuthClient(
          calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl),
          section.tokenUrl,
          section.clientId,
          section.clientSecret,
          TokenEndpointAuthMethod::ClientSecretPost,
          connection);

      json::Object result = customOauthToJson("testuser", customOauth, connection);

      json::Array integrations = result["integrations"].getArray();
      json::Object integration = integrations[0].getObject();

      CHECK(integration["name"].getString() == "test-key");
      CHECK_FALSE(integration.hasMember("display_name"));
   }

   SECTION("Handles integration without scopes")
   {
      custom_oauth::Section section = createTestSection("test-key",
                                                        "Test",
                                                        "client-id",
                                                        "client-secret",
                                                        "https://example.com/auth",
                                                        "https://example.com/token",
                                                        {});
      CustomOauth customOauth = createTestCustomOauth({section});
      openid_auth::registerOAuthClient(
          calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl),
          section.tokenUrl,
          section.clientId,
          section.clientSecret,
          TokenEndpointAuthMethod::ClientSecretPost,
          connection);

      json::Object result = customOauthToJson("testuser", customOauth, connection);

      json::Array integrations = result["integrations"].getArray();
      REQUIRE(integrations.getSize() == 1);
      json::Object integration = integrations[0].getObject();

      REQUIRE(integration.hasMember("scopes"));
      json::Value scopesVal = integration["scopes"];
      REQUIRE(scopesVal.isArray());
      json::Array scopes = integration["scopes"].getArray();
      CHECK(scopes.getSize() == 0);
   }

   SECTION("Marks integration as authenticated when token exists")
   {
      custom_oauth::Section section = createTestSection();
      CustomOauth customOauth = createTestCustomOauth({section});
      openid_auth::registerOAuthClient(
          calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl),
          section.tokenUrl,
          section.clientId,
          section.clientSecret,
          TokenEndpointAuthMethod::ClientSecretPost,
          connection);

      // Register an OAuth token for this issuer
      boost::posix_time::ptime expiry =
          boost::posix_time::second_clock::universal_time() + boost::posix_time::minutes(60);
      std::string issuer = calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl);

      auto oauthClientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer, section.clientId), connection);
      REQUIRE(oauthClientResult);
      REQUIRE(oauthClientResult.value().exists);
      std::string clientUuid = oauthClientResult.value().integrationUuid;

      REQUIRE_FALSE(registerOAuthToken("testuser",
                                       clientUuid,
                                       "read write",
                                       "test-access-token",
                                       expiry,
                                       "test-refresh-token",
                                       connection));

      json::Object result = customOauthToJson("testuser", customOauth, connection);

      json::Array integrations = result["integrations"].getArray();
      REQUIRE(integrations.getSize() == 1);
      json::Object integration = integrations[0].getObject();

      CHECK(integration["authenticated"].getBool() == true);
   }

   SECTION("Sets error for integration with validation errors")
   {
      custom_oauth::Section section = createTestSection();
      Error testError(
          rstudio::server::admin_ui::validation::errc::Any, "Integration error", ERROR_LOCATION);
      validation::ValidationError validationError{validation::ValidationErrorLevel::Error,
                                                  testError};
      section.validationErrors.push_back(validationError);

      CustomOauth customOauth = createTestCustomOauth({section});

      json::Object result = customOauthToJson("testuser", customOauth, connection);

      json::Array integrations = result["integrations"].getArray();
      REQUIRE(integrations.getSize() == 1);
      json::Object integration = integrations[0].getObject();

      REQUIRE(integration.hasMember("error"));
      json::Object error = integration["error"].getObject();
      REQUIRE(error.hasMember("code"));
      CHECK(error["code"].getInt() == 1); // ValidationErrorsCategory error
      REQUIRE(error.hasMember("category"));
      CHECK(error["category"].getString() == "ValidationErrorsCategory");
      REQUIRE(error.hasMember("message"));
      CHECK(error["message"].getString().find("validation errors") != std::string::npos);
   }

   SECTION("Does not set error for integration with non-critical validation errors")
   {
      custom_oauth::Section section = createTestSection();
      openid_auth::registerOAuthClient(
          calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl),
          section.tokenUrl,
          section.clientId,
          section.clientSecret,
          TokenEndpointAuthMethod::ClientSecretPost,
          connection);
      Error warningError(
          rstudio::server::admin_ui::validation::errc::Any, "Warning message", ERROR_LOCATION);
      validation::ValidationError warningValidationError{
          validation::ValidationErrorLevel::Warning, warningError};
      section.validationErrors.push_back(warningValidationError);

      Error infoError(
          rstudio::server::admin_ui::validation::errc::Any, "Info message", ERROR_LOCATION);
      validation::ValidationError infoValidationError{validation::ValidationErrorLevel::Info,
                                                      infoError};
      section.validationErrors.push_back(infoValidationError);

      CustomOauth customOauth = createTestCustomOauth({section});

      json::Object result = customOauthToJson("testuser", customOauth, connection);

      json::Array integrations = result["integrations"].getArray();
      REQUIRE(integrations.getSize() == 1);
      json::Object integration = integrations[0].getObject();

      // Should NOT have an error attached for Warning/Info level errors
      CHECK_FALSE(integration.hasMember("error"));
      // Should still include all the integration details
      CHECK(integration["name"].getString() == "test-provider");
      CHECK(integration["issuer"].getString() == "https://example.com/oauth");
   }

   SECTION("Sets error for integration with invalid issuer")
   {
      custom_oauth::Section section = createTestSection(
          "test", "Test", "client-id", "client-secret", "invalid-auth-url", "invalid-token-url");
      CustomOauth customOauth = createTestCustomOauth({section});

      json::Object result = customOauthToJson("testuser", customOauth, connection);

      json::Array integrations = result["integrations"].getArray();
      REQUIRE(integrations.getSize() == 1);
      json::Object integration = integrations[0].getObject();

      CHECK(integration["issuer"].getString() == "");
      REQUIRE(integration.hasMember("error"));
   }

   SECTION("Handles multiple integrations")
   {
      std::vector<custom_oauth::Section> sections = {
          createTestSection("provider1", "Provider 1", "client1", "secret1"),
          createTestSection("provider2", "Provider 2", "client2", "secret2")};

      CustomOauth customOauth = createTestCustomOauth(sections);
      for (const auto& section : sections)
      {
         openid_auth::registerOAuthClient(
             calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl),
             section.tokenUrl,
             section.clientId,
             section.clientSecret,
             TokenEndpointAuthMethod::ClientSecretPost,
             connection);
      }

      json::Object result = customOauthToJson("testuser", customOauth, connection);

      json::Array integrations = result["integrations"].getArray();
      REQUIRE(integrations.getSize() == 2);

      json::Object integration1 = integrations[0].getObject();
      json::Object integration2 = integrations[1].getObject();

      CHECK(integration1["name"].getString() == "provider1");
      CHECK(integration2["name"].getString() == "provider2");
   }

   SECTION("Sets error when client integration not found in database")
   {
      custom_oauth::Section section = createTestSection();
      CustomOauth customOauth = createTestCustomOauth({section});

      json::Object result = customOauthToJson("testuser", customOauth, connection);

      json::Array integrations = result["integrations"].getArray();
      REQUIRE(integrations.getSize() == 1);
      json::Object integration = integrations[0].getObject();

      REQUIRE(integration.hasMember("error"));
      json::Object error = integration["error"].getObject();
      REQUIRE(error.hasMember("code"));
      CHECK(error["code"].getInt() == 1); // ValidationErrorsCategory error
      REQUIRE(error.hasMember("category"));
      CHECK(error["category"].getString() == "ValidationErrorsCategory");
      REQUIRE(error.hasMember("message"));
      CHECK(error["message"].getString().find("has validation errors") != std::string::npos);
   }

   SECTION("Sets error when client integration found in database has mismatched client ID")
   {
      custom_oauth::Section section = createTestSection();
      CustomOauth customOauth = createTestCustomOauth({section});
      // Register client with different client ID
      openid_auth::registerOAuthClient(
          calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl),
          section.tokenUrl,
          "different-client-id",
          section.clientSecret,
          TokenEndpointAuthMethod::ClientSecretPost,
          connection);

      json::Object result = customOauthToJson("testuser", customOauth, connection);

      json::Array integrations = result["integrations"].getArray();
      REQUIRE(integrations.getSize() == 1);
      json::Object integration = integrations[0].getObject();

      REQUIRE(integration.hasMember("error"));
      json::Object error = integration["error"].getObject();
      REQUIRE(error.hasMember("code"));
      CHECK(error["code"].getInt() == 1); // ValidationErrorsCategory error
      REQUIRE(error.hasMember("category"));
      CHECK(error["category"].getString() == "ValidationErrorsCategory");
      REQUIRE(error.hasMember("message"));
      CHECK(error["message"].getString().find("has validation errors") != std::string::npos);
   }

   cleanupTestDatabase(dbPath);
}

TEST_CASE("setCustomOAuthIntegrations", "[oauth][registration]")
{
   SECTION("Skips integration with critical validation errors")
   {
      auto [dbPath, conn] = setupTestDatabase();
      custom_oauth::Section section = createTestSection();
      Error testError(
          rstudio::server::admin_ui::validation::errc::Any, "Validation error", ERROR_LOCATION);
      validation::ValidationError validationError{validation::ValidationErrorLevel::Error,
                                                  testError};
      section.validationErrors.push_back(validationError);

      setCustomOAuthIntegrations({section}, conn);

      std::string issuer = calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl);

      Result<OauthClient> clientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer), conn);
      REQUIRE(clientResult);
      const OauthClient& client = clientResult.value();
      CHECK_FALSE(client.exists);

      cleanupTestDatabase(dbPath);
   }

   SECTION("Does not skip integration with non-critical validation errors")
   {
      auto [dbPath, conn] = setupTestDatabase();
      custom_oauth::Section section = createTestSection();
      Error testError(
          rstudio::server::admin_ui::validation::errc::Any, "Warning message", ERROR_LOCATION);
      validation::ValidationError validationError{validation::ValidationErrorLevel::Warning,
                                                  testError};
      section.validationErrors.push_back(validationError);

      custom_oauth::Section sectionInfoError =
          createTestSection("info-provider",
                            "Info Provider",
                            "info-client-id",
                            "info-client-secret",
                            "https://info.example.com/oauth/authorize",
                            "https://info.example.com/oauth/token");
      Error infoTestError(
          rstudio::server::admin_ui::validation::errc::Any, "Info message", ERROR_LOCATION);
      validation::ValidationError infoValidationError{validation::ValidationErrorLevel::Info,
                                                      infoTestError};
      sectionInfoError.validationErrors.push_back(infoValidationError);

      setCustomOAuthIntegrations({section, sectionInfoError}, conn);

      std::string issuer = calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl);

      Result<OauthClient> clientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer), conn);
      REQUIRE(clientResult);
      const OauthClient& client = clientResult.value();
      CHECK(client.exists);

      CHECK(client.clientId == section.clientId);
      CHECK(client.tokenUrl == section.tokenUrl);
      CHECK(client.clientSecret == section.clientSecret);

      issuer =
          calculateIssuerFromEndpoints(sectionInfoError.authorizeUrl, sectionInfoError.tokenUrl);
      clientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer), conn);
      REQUIRE(clientResult);
      const OauthClient& client2 = clientResult.value();
      CHECK(client2.exists);

      CHECK(client2.clientId == sectionInfoError.clientId);
      CHECK(client2.tokenUrl == sectionInfoError.tokenUrl);
      CHECK(client2.clientSecret == sectionInfoError.clientSecret);

      cleanupTestDatabase(dbPath);
   }

   SECTION("Skips integration with critical errors but still registers those "
           "without")
   {
      auto [dbPath, conn] = setupTestDatabase();
      custom_oauth::Section validSection =
          createTestSection("valid-provider",
                            "Valid Provider",
                            "valid-client-id",
                            "valid-client-secret",
                            "https://valid.example.com/oauth/authorize",
                            "https://valid.example.com/oauth/token");
      custom_oauth::Section invalidSection = createTestSection("invalid-provider",
                                                               "Invalid Provider",
                                                               "invalid-client-id",
                                                               "invalid-client-secret",
                                                               "invalid-auth-url",
                                                               "invalid-token-url");
      Error testError(
          rstudio::server::admin_ui::validation::errc::Any, "Validation error", ERROR_LOCATION);
      validation::ValidationError validationError{validation::ValidationErrorLevel::Error,
                                                  testError};
      invalidSection.validationErrors.push_back(validationError);

      setCustomOAuthIntegrations({validSection, invalidSection}, conn);

      std::string issuer =
          calculateIssuerFromEndpoints(validSection.authorizeUrl, validSection.tokenUrl);

      Result<OauthClient> clientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer), conn);
      REQUIRE(clientResult);
      const OauthClient& client = clientResult.value();
      CHECK(client.exists);

      CHECK(client.clientId == validSection.clientId);
      CHECK(client.tokenUrl == validSection.tokenUrl);
      CHECK(client.clientSecret == validSection.clientSecret);

      issuer = calculateIssuerFromEndpoints(invalidSection.authorizeUrl, invalidSection.tokenUrl);
      clientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer), conn);
      REQUIRE(clientResult);
      const OauthClient& client2 = clientResult.value();
      CHECK_FALSE(client2.exists);

      cleanupTestDatabase(dbPath);
   }

   SECTION("Registers valid integration")
   {
      auto [dbPath, conn] = setupTestDatabase();
      custom_oauth::Section section = createTestSection();

      setCustomOAuthIntegrations({section}, conn);

      std::string issuer = calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl);

      Result<OauthClient> clientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer), conn);
      REQUIRE(clientResult);
      const OauthClient& client = clientResult.value();
      REQUIRE(client.exists);

      CHECK(client.clientId == section.clientId);
      CHECK(client.tokenUrl == section.tokenUrl);
      CHECK(client.clientSecret == section.clientSecret);

      CHECK(issuer == "https://example.com/oauth");

      cleanupTestDatabase(dbPath);
   }

   SECTION("Registers multiple valid integrations")
   {
      auto [dbPath, conn] = setupTestDatabase();
      std::vector<custom_oauth::Section> sections = {
          createTestSection("provider1",
                            "Provider 1",
                            "client1",
                            "secret1",
                            "https://provider1.com/auth",
                            "https://provider1.com/token"),
          createTestSection("provider2",
                            "Provider 2",
                            "client2",
                            "secret2",
                            "https://provider2.com/auth",
                            "https://provider2.com/token")};

      setCustomOAuthIntegrations(sections, conn);

      for (const auto& section : sections)
      {
         std::string issuer = calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl);

         Result<OauthClient> clientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer), conn);
         REQUIRE(clientResult);
         const OauthClient& client = clientResult.value();
         REQUIRE(client.exists);

         CHECK(client.clientId == section.clientId);
         CHECK(client.tokenUrl == section.tokenUrl);
         CHECK(client.clientSecret == section.clientSecret);
      }

      cleanupTestDatabase(dbPath);
   }
}

TEST_CASE("CustomOauth integration tests", "[oauth][integration]")
{
   SECTION("End-to-end flow with database")
   {
      auto [dbPath, conn] = setupTestDatabase();

      conn->executeStr("INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
                       "VALUES ('integrationuser@example.com', 'integrationuser', "
                       "'2025-01-01T12:00:00Z')");

      std::vector<custom_oauth::Section> sections = {
          createTestSection("github",
                            "GitHub",
                            "github-client-id",
                            "github-client-secret",
                            "https://github.com/login/oauth/authorize",
                            "https://github.com/login/oauth/access_token"),
          createTestSection("google",
                            "Google",
                            "google-client-id",
                            "google-client-secret",
                            "https://accounts.google.com/o/oauth2/v2/auth",
                            "https://oauth2.googleapis.com/token")};

      setCustomOAuthIntegrations(sections, conn);

      CustomOauth customOauth = createTestCustomOauth(sections);
      json::Object result = customOauthToJson("integrationuser", customOauth, conn);

      CHECK(result["type"].getString() == "custom");
      REQUIRE(result["integrations"].isArray());

      json::Array integrations = result["integrations"].getArray();
      REQUIRE(integrations.getSize() == 2);

      json::Object githubIntegration = integrations[0].getObject();
      CHECK(githubIntegration["name"].getString() == "github");
      CHECK(githubIntegration["display_name"].getString() == "GitHub");
      CHECK(githubIntegration["issuer"].getString() == "https://github.com/login/oauth");

      json::Object googleIntegration = integrations[1].getObject();
      CHECK(googleIntegration["name"].getString() == "google");
      CHECK(googleIntegration["display_name"].getString() == "Google");
      CHECK(googleIntegration["issuer"].getString() == "https://accounts.google.com");

      cleanupTestDatabase(dbPath);
   }
}

} // namespace rstudio::server::oauth_integrations::tests
