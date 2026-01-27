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

#include <gtest/gtest.h>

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

TEST(CalculateIssuerFromEndpoints, ReturnsEmptyStringForEmptyInputs)
{
   EXPECT_EQ(calculateIssuerFromEndpoints("", ""), "");
   EXPECT_EQ(calculateIssuerFromEndpoints("https://example.com/auth", ""), "");
   EXPECT_EQ(calculateIssuerFromEndpoints("", "https://example.com/token"), "");
}

TEST(CalculateIssuerFromEndpoints, ReturnsEmptyStringForInvalidUrls)
{
   EXPECT_EQ(calculateIssuerFromEndpoints("not-a-url", "also-not-a-url"), "");
   EXPECT_EQ(calculateIssuerFromEndpoints("https://example.com/auth", "not-a-url"), "");
   EXPECT_EQ(calculateIssuerFromEndpoints("not-a-url", "https://example.com/token"), "");
}

TEST(CalculateIssuerFromEndpoints, ReturnsDomainForDifferentProtocols)
{
   std::string authUrl = "https://example.com/oauth/authorize";
   std::string tokenUrl = "http://example.com/oauth/token";
   std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
   EXPECT_EQ(result, "https://example.com");
}

TEST(CalculateIssuerFromEndpoints, ReturnsDomainForDifferentHosts)
{
   std::string authUrl = "https://auth.example.com/oauth/authorize";
   std::string tokenUrl = "https://token.example.com/oauth/token";
   std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
   EXPECT_EQ(result, "https://auth.example.com");
}

TEST(CalculateIssuerFromEndpoints, CalculatesCommonPathBasicCommonPath)
{
   std::string authUrl = "https://example.com/oauth/v1/authorize";
   std::string tokenUrl = "https://example.com/oauth/v1/token";
   std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
   EXPECT_EQ(result, "https://example.com/oauth/v1");
}

TEST(CalculateIssuerFromEndpoints, CalculatesCommonPathRootLevel)
{
   std::string authUrl = "https://example.com/oauth/authorize";
   std::string tokenUrl = "https://example.com/oauth/token";
   std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
   EXPECT_EQ(result, "https://example.com/oauth");
}

TEST(CalculateIssuerFromEndpoints, CalculatesCommonPathNoCommonPathBeyondRoot)
{
   std::string authUrl = "https://example.com/auth/authorize";
   std::string tokenUrl = "https://example.com/token/access";
   std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
   EXPECT_EQ(result, "https://example.com");
}

TEST(CalculateIssuerFromEndpoints, CalculatesCommonPathDeepCommonPath)
{
   std::string authUrl = "https://example.com/api/v2/oauth/authorize";
   std::string tokenUrl = "https://example.com/api/v2/oauth/token";
   std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
   EXPECT_EQ(result, "https://example.com/api/v2/oauth");
}

TEST(CalculateIssuerFromEndpoints, HandlesUrlsWithQueryParameters)
{
   std::string authUrl = "https://example.com/oauth/authorize?response_type=code";
   std::string tokenUrl = "https://example.com/oauth/token?grant_type=authorization_code";
   std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
   EXPECT_EQ(result, "https://example.com/oauth");
}

TEST(CalculateIssuerFromEndpoints, HandlesUrlsWithFragments)
{
   std::string authUrl = "https://example.com/oauth/authorize#section1";
   std::string tokenUrl = "https://example.com/oauth/token#section2";
   std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
   EXPECT_EQ(result, "https://example.com/oauth");
}

TEST(CalculateIssuerFromEndpoints, RealWorldExampleGitHubOAuth)
{
   std::string authUrl = "https://github.com/login/oauth/authorize";
   std::string tokenUrl = "https://github.com/login/oauth/access_token";
   std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
   EXPECT_EQ(result, "https://github.com/login/oauth");
}

TEST(CalculateIssuerFromEndpoints, RealWorldExampleGoogleOAuth)
{
   std::string authUrl = "https://accounts.google.com/o/oauth2/v2/auth";
   std::string tokenUrl = "https://oauth2.googleapis.com/token";
   std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
   EXPECT_EQ(result, "https://accounts.google.com");
}

TEST(CalculateIssuerFromEndpoints, RealWorldExampleAzureAd)
{
   std::string authUrl = "https://login.microsoftonline.com/tenant/oauth2/v2.0/authorize";
   std::string tokenUrl = "https://login.microsoftonline.com/tenant/oauth2/v2.0/token";
   std::string result = calculateIssuerFromEndpoints(authUrl, tokenUrl);
   EXPECT_EQ(result, "https://login.microsoftonline.com/tenant/oauth2/v2.0");
}

TEST(CustomOauthToJson, ReturnsErrorForCustomOauthWithValidationErrors)
{
   auto [dbPath, connection] = setupTestDatabase();

   connection->executeStr("INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
                          "VALUES ('testuser@example.com', 'testuser', '2025-01-01T12:00:00Z')");

   CustomOauth customOauth = createTestCustomOauth();
   Error simulatedError(validation::errc::Any, "Simulated validation error", ERROR_LOCATION);
   validation::ValidationError validationError{validation::ValidationErrorLevel::Error,
                                               simulatedError};
   customOauth.validationErrors.push_back(validationError);

   json::Object result = customOauthToJson("testuser", customOauth, connection);
   const auto resultString = result.write();

   ASSERT_TRUE(result.hasMember("error"));
   json::Object errorResult = result["error"].getObject();
   ASSERT_TRUE(errorResult.hasMember("code"));
   EXPECT_EQ(errorResult["code"].getInt(), 1);
   ASSERT_TRUE(errorResult.hasMember("category"));
   EXPECT_EQ(errorResult["category"].getString(), "ValidationErrorsCategory");
   ASSERT_TRUE(errorResult.hasMember("message"));
   EXPECT_NE(errorResult["message"].getString().find("validation errors"), std::string::npos);

   cleanupTestDatabase(dbPath);
}

TEST(CustomOauthToJson, ReturnsValidJsonForGoodConfiguration)
{
   auto [dbPath, connection] = setupTestDatabase();

   connection->executeStr("INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
                          "VALUES ('testuser@example.com', 'testuser', '2025-01-01T12:00:00Z')");

   custom_oauth::Section section = createTestSection();
   CustomOauth customOauth = createTestCustomOauth({section});

   json::Object result = customOauthToJson("testuser", customOauth, connection);

   EXPECT_EQ(result["type"].getString(), "custom");
   ASSERT_TRUE(result.hasMember("integrations"));
   ASSERT_TRUE(result["integrations"].isArray());

   json::Array integrations = result["integrations"].getArray();
   ASSERT_EQ(integrations.getSize(), 1);

   json::Object integration = integrations[0].getObject();
   EXPECT_EQ(integration["type"].getString(), "custom");
   EXPECT_EQ(integration["name"].getString(), "test-provider");
   EXPECT_EQ(integration["display_name"].getString(), "Test Provider");
   EXPECT_EQ(integration["client_id"].getString(), "test-client-id");
   EXPECT_EQ(integration["auth_url"].getString(), "https://example.com/oauth/authorize");
   EXPECT_EQ(integration["token_url"].getString(), "https://example.com/oauth/token");
   EXPECT_EQ(integration["issuer"].getString(), "https://example.com/oauth");
   EXPECT_EQ(integration["authenticated"].getBool(), false);

   ASSERT_TRUE(integration.hasMember("scopes"));
   ASSERT_TRUE(integration["scopes"].isArray());
   json::Array scopes = integration["scopes"].getArray();
   ASSERT_EQ(scopes.getSize(), 2);
   EXPECT_EQ(scopes[0].getString(), "read");
   EXPECT_EQ(scopes[1].getString(), "write");

   cleanupTestDatabase(dbPath);
}

TEST(CustomOauthToJson, HandlesIntegrationWithoutDisplayName)
{
   auto [dbPath, connection] = setupTestDatabase();

   connection->executeStr("INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
                          "VALUES ('testuser@example.com', 'testuser', '2025-01-01T12:00:00Z')");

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

   EXPECT_EQ(integration["name"].getString(), "test-key");
   EXPECT_FALSE(integration.hasMember("display_name"));

   cleanupTestDatabase(dbPath);
}

TEST(CustomOauthToJson, HandlesIntegrationWithoutScopes)
{
   auto [dbPath, connection] = setupTestDatabase();

   connection->executeStr("INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
                          "VALUES ('testuser@example.com', 'testuser', '2025-01-01T12:00:00Z')");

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
   ASSERT_EQ(integrations.getSize(), 1);
   json::Object integration = integrations[0].getObject();

   ASSERT_TRUE(integration.hasMember("scopes"));
   json::Value scopesVal = integration["scopes"];
   ASSERT_TRUE(scopesVal.isArray());
   json::Array scopes = integration["scopes"].getArray();
   EXPECT_EQ(scopes.getSize(), 0);

   cleanupTestDatabase(dbPath);
}

TEST(CustomOauthToJson, MarksIntegrationAsAuthenticatedWhenTokenExists)
{
   auto [dbPath, connection] = setupTestDatabase();

   connection->executeStr("INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
                          "VALUES ('testuser@example.com', 'testuser', '2025-01-01T12:00:00Z')");

   custom_oauth::Section section = createTestSection();
   CustomOauth customOauth = createTestCustomOauth({section});
   openid_auth::registerOAuthClient(
       calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl),
       section.tokenUrl,
       section.clientId,
       section.clientSecret,
       TokenEndpointAuthMethod::ClientSecretPost,
       connection);

   boost::posix_time::ptime expiry =
       boost::posix_time::second_clock::universal_time() + boost::posix_time::minutes(60);
   std::string issuer = calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl);

   auto oauthClientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer, section.clientId), connection);
   ASSERT_TRUE(oauthClientResult);
   ASSERT_TRUE(oauthClientResult.value().exists);
   std::string clientUuid = oauthClientResult.value().integrationUuid;

   ASSERT_FALSE(registerOAuthToken("testuser",
                                    clientUuid,
                                    "read write",
                                    "test-access-token",
                                    expiry,
                                    "test-refresh-token",
                                    connection));

   json::Object result = customOauthToJson("testuser", customOauth, connection);

   json::Array integrations = result["integrations"].getArray();
   ASSERT_EQ(integrations.getSize(), 1);
   json::Object integration = integrations[0].getObject();

   EXPECT_EQ(integration["authenticated"].getBool(), true);

   cleanupTestDatabase(dbPath);
}

TEST(CustomOauthToJson, SetsErrorForIntegrationWithValidationErrors)
{
   auto [dbPath, connection] = setupTestDatabase();

   connection->executeStr("INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
                          "VALUES ('testuser@example.com', 'testuser', '2025-01-01T12:00:00Z')");

   custom_oauth::Section section = createTestSection();
   Error testError(
       rstudio::server::admin_ui::validation::errc::Any, "Integration error", ERROR_LOCATION);
   validation::ValidationError validationError{validation::ValidationErrorLevel::Error,
                                               testError};
   section.validationErrors.push_back(validationError);

   CustomOauth customOauth = createTestCustomOauth({section});

   json::Object result = customOauthToJson("testuser", customOauth, connection);

   json::Array integrations = result["integrations"].getArray();
   ASSERT_EQ(integrations.getSize(), 1);
   json::Object integration = integrations[0].getObject();

   ASSERT_TRUE(integration.hasMember("error"));
   json::Object error = integration["error"].getObject();
   ASSERT_TRUE(error.hasMember("code"));
   EXPECT_EQ(error["code"].getInt(), 1);
   ASSERT_TRUE(error.hasMember("category"));
   EXPECT_EQ(error["category"].getString(), "ValidationErrorsCategory");
   ASSERT_TRUE(error.hasMember("message"));
   EXPECT_NE(error["message"].getString().find("validation errors"), std::string::npos);

   cleanupTestDatabase(dbPath);
}

TEST(CustomOauthToJson, DoesNotSetErrorForIntegrationWithNonCriticalValidationErrors)
{
   auto [dbPath, connection] = setupTestDatabase();

   connection->executeStr("INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
                          "VALUES ('testuser@example.com', 'testuser', '2025-01-01T12:00:00Z')");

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
   ASSERT_EQ(integrations.getSize(), 1);
   json::Object integration = integrations[0].getObject();

   EXPECT_FALSE(integration.hasMember("error"));
   EXPECT_EQ(integration["name"].getString(), "test-provider");
   EXPECT_EQ(integration["issuer"].getString(), "https://example.com/oauth");

   cleanupTestDatabase(dbPath);
}

TEST(CustomOauthToJson, SetsErrorForIntegrationWithInvalidIssuer)
{
   auto [dbPath, connection] = setupTestDatabase();

   connection->executeStr("INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
                          "VALUES ('testuser@example.com', 'testuser', '2025-01-01T12:00:00Z')");

   custom_oauth::Section section = createTestSection(
       "test", "Test", "client-id", "client-secret", "invalid-auth-url", "invalid-token-url");
   CustomOauth customOauth = createTestCustomOauth({section});

   json::Object result = customOauthToJson("testuser", customOauth, connection);

   json::Array integrations = result["integrations"].getArray();
   ASSERT_EQ(integrations.getSize(), 1);
   json::Object integration = integrations[0].getObject();

   EXPECT_EQ(integration["issuer"].getString(), "");
   ASSERT_TRUE(integration.hasMember("error"));

   cleanupTestDatabase(dbPath);
}

TEST(CustomOauthToJson, HandlesMultipleIntegrations)
{
   auto [dbPath, connection] = setupTestDatabase();

   connection->executeStr("INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
                          "VALUES ('testuser@example.com', 'testuser', '2025-01-01T12:00:00Z')");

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
   ASSERT_EQ(integrations.getSize(), 2);

   json::Object integration1 = integrations[0].getObject();
   json::Object integration2 = integrations[1].getObject();

   EXPECT_EQ(integration1["name"].getString(), "provider1");
   EXPECT_EQ(integration2["name"].getString(), "provider2");

   cleanupTestDatabase(dbPath);
}

TEST(CustomOauthToJson, SetsErrorWhenClientIntegrationNotFoundInDatabase)
{
   auto [dbPath, connection] = setupTestDatabase();

   connection->executeStr("INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
                          "VALUES ('testuser@example.com', 'testuser', '2025-01-01T12:00:00Z')");

   custom_oauth::Section section = createTestSection();
   CustomOauth customOauth = createTestCustomOauth({section});

   json::Object result = customOauthToJson("testuser", customOauth, connection);

   json::Array integrations = result["integrations"].getArray();
   ASSERT_EQ(integrations.getSize(), 1);
   json::Object integration = integrations[0].getObject();

   ASSERT_TRUE(integration.hasMember("error"));
   json::Object error = integration["error"].getObject();
   ASSERT_TRUE(error.hasMember("code"));
   EXPECT_EQ(error["code"].getInt(), 1);
   ASSERT_TRUE(error.hasMember("category"));
   EXPECT_EQ(error["category"].getString(), "ValidationErrorsCategory");
   ASSERT_TRUE(error.hasMember("message"));
   EXPECT_NE(error["message"].getString().find("has validation errors"), std::string::npos);

   cleanupTestDatabase(dbPath);
}

TEST(CustomOauthToJson, SetsErrorWhenClientIntegrationFoundInDatabaseHasMismatchedClientId)
{
   auto [dbPath, connection] = setupTestDatabase();

   connection->executeStr("INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
                          "VALUES ('testuser@example.com', 'testuser', '2025-01-01T12:00:00Z')");

   custom_oauth::Section section = createTestSection();
   CustomOauth customOauth = createTestCustomOauth({section});
   openid_auth::registerOAuthClient(
       calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl),
       section.tokenUrl,
       "different-client-id",
       section.clientSecret,
       TokenEndpointAuthMethod::ClientSecretPost,
       connection);

   json::Object result = customOauthToJson("testuser", customOauth, connection);

   json::Array integrations = result["integrations"].getArray();
   ASSERT_EQ(integrations.getSize(), 1);
   json::Object integration = integrations[0].getObject();

   ASSERT_TRUE(integration.hasMember("error"));
   json::Object error = integration["error"].getObject();
   ASSERT_TRUE(error.hasMember("code"));
   EXPECT_EQ(error["code"].getInt(), 1);
   ASSERT_TRUE(error.hasMember("category"));
   EXPECT_EQ(error["category"].getString(), "ValidationErrorsCategory");
   ASSERT_TRUE(error.hasMember("message"));
   EXPECT_NE(error["message"].getString().find("has validation errors"), std::string::npos);

   cleanupTestDatabase(dbPath);
}

TEST(SetCustomOAuthIntegrations, SkipsIntegrationWithCriticalValidationErrors)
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
   ASSERT_TRUE(clientResult);
   const OauthClient& client = clientResult.value();
   EXPECT_FALSE(client.exists);

   cleanupTestDatabase(dbPath);
}

TEST(SetCustomOAuthIntegrations, DoesNotSkipIntegrationWithNonCriticalValidationErrors)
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
   ASSERT_TRUE(clientResult);
   const OauthClient& client = clientResult.value();
   EXPECT_TRUE(client.exists);

   EXPECT_EQ(client.clientId, section.clientId);
   EXPECT_EQ(client.tokenUrl, section.tokenUrl);
   EXPECT_EQ(client.clientSecret, section.clientSecret);

   issuer =
       calculateIssuerFromEndpoints(sectionInfoError.authorizeUrl, sectionInfoError.tokenUrl);
   clientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer), conn);
   ASSERT_TRUE(clientResult);
   const OauthClient& client2 = clientResult.value();
   EXPECT_TRUE(client2.exists);

   EXPECT_EQ(client2.clientId, sectionInfoError.clientId);
   EXPECT_EQ(client2.tokenUrl, sectionInfoError.tokenUrl);
   EXPECT_EQ(client2.clientSecret, sectionInfoError.clientSecret);

   cleanupTestDatabase(dbPath);
}

TEST(SetCustomOAuthIntegrations, SkipsIntegrationWithCriticalErrorsButStillRegistersThoseWithout)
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
   ASSERT_TRUE(clientResult);
   const OauthClient& client = clientResult.value();
   EXPECT_TRUE(client.exists);

   EXPECT_EQ(client.clientId, validSection.clientId);
   EXPECT_EQ(client.tokenUrl, validSection.tokenUrl);
   EXPECT_EQ(client.clientSecret, validSection.clientSecret);

   issuer = calculateIssuerFromEndpoints(invalidSection.authorizeUrl, invalidSection.tokenUrl);
   clientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer), conn);
   ASSERT_TRUE(clientResult);
   const OauthClient& client2 = clientResult.value();
   EXPECT_FALSE(client2.exists);

   cleanupTestDatabase(dbPath);
}

TEST(SetCustomOAuthIntegrations, RegistersValidIntegration)
{
   auto [dbPath, conn] = setupTestDatabase();
   custom_oauth::Section section = createTestSection();

   setCustomOAuthIntegrations({section}, conn);

   std::string issuer = calculateIssuerFromEndpoints(section.authorizeUrl, section.tokenUrl);

   Result<OauthClient> clientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer), conn);
   ASSERT_TRUE(clientResult);
   const OauthClient& client = clientResult.value();
   ASSERT_TRUE(client.exists);

   EXPECT_EQ(client.clientId, section.clientId);
   EXPECT_EQ(client.tokenUrl, section.tokenUrl);
   EXPECT_EQ(client.clientSecret, section.clientSecret);

   EXPECT_EQ(issuer, "https://example.com/oauth");

   cleanupTestDatabase(dbPath);
}

TEST(SetCustomOAuthIntegrations, RegistersMultipleValidIntegrations)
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

      Result<OauthClient> clientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer, section.clientId), conn);
      ASSERT_TRUE(clientResult);
      const OauthClient& client = clientResult.value();
      ASSERT_TRUE(client.exists);

      EXPECT_EQ(client.clientId, section.clientId);
      EXPECT_EQ(client.tokenUrl, section.tokenUrl);
      EXPECT_EQ(client.clientSecret, section.clientSecret);
   }

   cleanupTestDatabase(dbPath);
}

TEST(CustomOauthIntegrationTests, EndToEndFlowWithDatabase)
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

   EXPECT_EQ(result["type"].getString(), "custom");
   ASSERT_TRUE(result["integrations"].isArray());

   json::Array integrations = result["integrations"].getArray();
   ASSERT_EQ(integrations.getSize(), 2);

   json::Object githubIntegration = integrations[0].getObject();
   EXPECT_EQ(githubIntegration["name"].getString(), "github");
   EXPECT_EQ(githubIntegration["display_name"].getString(), "GitHub");
   EXPECT_EQ(githubIntegration["issuer"].getString(), "https://github.com/login/oauth");

   json::Object googleIntegration = integrations[1].getObject();
   EXPECT_EQ(googleIntegration["name"].getString(), "google");
   EXPECT_EQ(googleIntegration["display_name"].getString(), "Google");
   EXPECT_EQ(googleIntegration["issuer"].getString(), "https://accounts.google.com");

   cleanupTestDatabase(dbPath);
}

} // namespace rstudio::server::oauth_integrations::tests
