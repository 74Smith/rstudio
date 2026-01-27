/*
 * TokenStoreTests.cpp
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

#include <tests/vendor/catch.hpp>

#include <boost/filesystem.hpp>

#include <core/DateTime.hpp>
#include <core/FileSerializer.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/system/System.hpp>

#include "../ServerDatabaseTests.hpp"
#include "TokenStore.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace rstudio::server::openid_auth;
using namespace rstudio::server::test;

namespace {

std::string registerClientAndGetUuid(const std::string& issuer,
                                      const std::string& clientId,
                                      boost::shared_ptr<IConnection> connection)
{
   Error error = registerOAuthClient(issuer,
                                     "https://example.com/token",
                                     clientId,
                                     "client_secret",
                                     TokenEndpointAuthMethod::ClientSecretBasic,
                                     connection);
   if (error)
   {
      return "";
   }

   auto clientResult = oauthClient(OauthClientIdentifier::fromIssuer(issuer, clientId), connection);
   if (!clientResult || !clientResult.value().exists)
   {
      return "";
   }

   return clientResult.value().integrationUuid;
}

void run(boost::shared_ptr<IConnection> connection)
{
   json::Object identity;
   bool exists;
   const boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
      boost::posix_time::minutes(60);

   connection->executeStr(
       "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
       "VALUES ('nobody@test.com', 'nobody', '2023-02-14T19:10:20.030951Z')");

   GIVEN("An initialized database connection")
   {
      THEN("Database queries for AWS web identities should not error")
      {
         CHECK_FALSE(awsWebIdentity("nobody", &identity, &exists, connection));
         CHECK_FALSE(exists);
      }

      WHEN("An AWS web identity is registered for a user")
      {
         REQUIRE_FALSE(registerAwsWebIdentity("nobody",
                                              // In practice this will be a JWT.
                                              "cf9075bca107d70217d97caa344c8db1",
                                              {"arn:aws:iam::1234567890:role/test"},
                                              "nobody@example.com",
                                              expiry,
                                              "d78f7c0635c66b4564d13278e5a38480",
                                              connection));

         THEN("It will be available for that user")
         {
            CHECK_FALSE(awsWebIdentity("nobody", &identity, &exists, connection));
            REQUIRE(exists);
            CHECK(identity["token"].getString() == "cf9075bca107d70217d97caa344c8db1");
            CHECK(identity["role_arns"].getArray()[0].getString() == "arn:aws:iam::1234567890:role/test");
            CHECK(identity["role_session_name"].getString() == "nobody@example.com");
            CHECK(identity["expiry"].getString() == date_time::format(expiry, date_time::kIso8601Format));
         }

         THEN("It can be replaced for that user")
         {
            CHECK_FALSE(registerAwsWebIdentity("nobody",
                                                "872efb02407248b048718f952d9e9f55",
                                                {
                                                   "arn:aws:iam::1234567890:role/test",
                                                   "arn:aws:iam::1234567890:role/test2",
                                                },
                                                "nobody@example.com",
                                                expiry,
                                                "d78f7c0635c66b4564d13278e5a38480",
                                                connection));
            CHECK_FALSE(awsWebIdentity("nobody", &identity, &exists, connection));
            REQUIRE(exists);
            CHECK(identity["token"].getString() == "872efb02407248b048718f952d9e9f55");
            CHECK(identity["role_arns"].getArray()[1].getString() == "arn:aws:iam::1234567890:role/test2");
         }

         THEN("It can be updated for that user")
         {
            CHECK_FALSE(updateStoredToken("nobody",
                                            "fc482108938e6fd527eb00817d62561c",
                                            expiry,
                                            "df34a564666dfb5a3a668fa8c0fdb210",
                                            connection));
            CHECK_FALSE(awsWebIdentity("nobody", &identity, &exists, connection));
            REQUIRE(exists);
            CHECK(identity["token"].getString() == "fc482108938e6fd527eb00817d62561c");
         }
      }

      THEN("Database queries for OAuth2 tokens should not error")
      {
         auto tokenResult = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "scope", false, false, connection);
         REQUIRE(tokenResult);
         CHECK_FALSE(tokenResult.value().exists);
      }

      WHEN("An OAuth token is registered for a user")
      {
         std::string clientUuid = registerClientAndGetUuid("issuer", "test_client_id", connection);
         REQUIRE_FALSE(clientUuid.empty());
         REQUIRE_FALSE(registerOAuthToken("nobody", clientUuid, "scope",
                                          "cf9075bca107d70217d97caa344c8db1",
                                          expiry,
                                          "d78f7c0635c66b4564d13278e5a38480",
                                          connection));

         THEN("It will be available for that user and a given scope")
         {
            auto tokenResult = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "scope", false, false, connection);
            REQUIRE(tokenResult);
            const OauthToken& tokenData = tokenResult.value();
            REQUIRE(tokenData.exists);
            CHECK(tokenData.token == "cf9075bca107d70217d97caa344c8db1");
            CHECK(tokenData.refreshToken == "d78f7c0635c66b4564d13278e5a38480");
            CHECK(tokenData.expiry == expiry);
         }

         THEN("It will be available for that user under that scope")
         {
            auto tokenResult = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "", false, false, connection);
            REQUIRE(tokenResult);
            const OauthToken& tokenData = tokenResult.value();
            REQUIRE(tokenData.exists);
            CHECK(tokenData.scope == "scope");
            CHECK(tokenData.token == "cf9075bca107d70217d97caa344c8db1");
            CHECK(tokenData.refreshToken == "d78f7c0635c66b4564d13278e5a38480");
            CHECK(tokenData.expiry == expiry);
         }

         THEN("But not under another scope")
         {
            auto tokenResult = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "scope2", false, false, connection);
            REQUIRE(tokenResult);
            REQUIRE_FALSE(tokenResult.value().exists);
         }

         THEN("It can be replaced for that user")
         {
            CHECK_FALSE(registerOAuthToken("nobody", clientUuid, "scope",
                                           "872efb02407248b048718f952d9e9f55",
                                           expiry,
                                           "d78f7c0635c66b4564d13278e5a38480",
                                           connection));
            auto tokenResult = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "scope", false, false, connection);
            REQUIRE(tokenResult);
            const OauthToken& tokenData = tokenResult.value();
            REQUIRE(tokenData.exists);
            CHECK(tokenData.token == "872efb02407248b048718f952d9e9f55");
         }

         THEN("It can be cleared for that user")
         {
            CHECK_FALSE(clearOAuthTokens("nobody", "issuer", connection));
            auto tokenResult = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "", false, false, connection);
            REQUIRE(tokenResult);
            CHECK_FALSE(tokenResult.value().exists);
         }
      }

      THEN("Database queries for OAuth2 clients should not error")
      {
         auto clientResult = oauthClient(OauthClientIdentifier::fromIssuer("issuer"), connection);
         REQUIRE(clientResult);
         CHECK_FALSE(clientResult.value().exists);
      }

      WHEN("An OAuth client is registered for a user")
      {
         REQUIRE_FALSE(registerOAuthClient("issuer",
                                           "token_url",
                                           "cf9075bca107d70217d97caa344c8db1",
                                           "d78f7c0635c66b4564d13278e5a38480",
                                           TokenEndpointAuthMethod::ClientSecretPost,
                                           connection));

         THEN("It will be available for that user")
         {
            auto clientResult = oauthClient(OauthClientIdentifier::fromIssuer("issuer"), connection);
            REQUIRE(clientResult);
            const OauthClient& client = clientResult.value();
            REQUIRE(client.exists);
            CHECK(client.tokenUrl == "token_url");
            CHECK(client.clientId == "cf9075bca107d70217d97caa344c8db1");
            CHECK(client.clientSecret == "d78f7c0635c66b4564d13278e5a38480");
            CHECK(client.tokenEndpointAuthMethod == TokenEndpointAuthMethod::ClientSecretPost);
         }

         THEN("It can be replaced for that user")
         {
            REQUIRE_FALSE(registerOAuthClient("issuer",
                                              "token_url2",
                                              "872efb02407248b048718f952d9e9f55",
                                              "cf9075bca107d70217d97caa344c8db1",
                                              TokenEndpointAuthMethod::ClientSecretBasic,
                                              connection));
            auto clientResult = oauthClient(OauthClientIdentifier::fromIssuer("issuer"), connection);
            REQUIRE(clientResult);
            const OauthClient& client = clientResult.value();
            REQUIRE(client.exists);
            CHECK(client.tokenUrl == "token_url2");
            CHECK(client.clientId == "872efb02407248b048718f952d9e9f55");
            CHECK(client.clientSecret == "cf9075bca107d70217d97caa344c8db1");
            CHECK(client.tokenEndpointAuthMethod == TokenEndpointAuthMethod::ClientSecretBasic);
         }
      }
   
      WHEN("Multiple OAuth tokens are registered for a user and issuer")
      {
         std::string clientUuid = registerClientAndGetUuid("issuer", "test_client_id", connection);
         REQUIRE_FALSE(clientUuid.empty());
         REQUIRE_FALSE(registerOAuthToken("noboby", clientUuid, "scope1",
                                          "cf9075bca107d70217d97caa344c8db1",
                                          expiry,
                                          "d78f7c0635c66b4564d13278e5a38480",
                                          connection));
         REQUIRE_FALSE(registerOAuthToken("noboby", clientUuid, "scope2",
                                          "872efb02407248b048718f952d9e9f55",
                                          expiry,
                                          "cf9075bca107d70217d97caa344c8db1",
                                          connection));

         THEN("They will be available for that user and issuer")
         {
            auto oauthTokensResult = oauthTokens("noboby", "issuer", connection);
            REQUIRE(oauthTokensResult);
            json::Array tokens = oauthTokensResult.value();
            REQUIRE(tokens.getSize() == 2);
            json::Object token1 = tokens[0].getObject();
            json::Object token2 = tokens[1].getObject();
            REQUIRE(token1.hasMember("token_scope"));
            REQUIRE(token1.hasMember("access_token"));
            REQUIRE(token1.hasMember("token_expiry"));
            REQUIRE(token2.hasMember("token_scope"));
            REQUIRE(token2.hasMember("access_token"));
            REQUIRE(token2.hasMember("token_expiry"));
            CHECK(token1["token_scope"].getString() == "scope1");
            CHECK(token1["access_token"].getString() == "cf9075bca107d70217d97caa344c8db1");
            CHECK(token1["token_expiry"].getString() == date_time::format(expiry, date_time::kIso8601Format));
            CHECK(token2["token_scope"].getString() == "scope2");
            CHECK(token2["access_token"].getString() == "872efb02407248b048718f952d9e9f55");
            CHECK(token2["token_expiry"].getString() == date_time::format(expiry, date_time::kIso8601Format));
         }
      }
   }
}

} // anonymous namespace

TEST_CASE("Token Store (Sqlite)", "[database][integration][sqlite]")
{
   // Create a database file in /tmp with a known name so we can inspect it
   // after failed test runs.
   boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
   FilePath dbPath = FilePath(boost::filesystem::canonical(tempPath).string())
      .completeChildPath("token-store-test.sqlite");

   boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);
   run(connection);

   REQUIRE_FALSE(dbPath.removeIfExists());
}

TEST_CASE("Token Store (Postgres)", "[database][integration][.postgres]")
{
   boost::shared_ptr<IConnection> connection = initializePostgresqlDatabase();
   run(connection);
}

#define REQUIRE_MALFORMED(e) { \
    Error error = e; \
    REQUIRE(error); \
    CHECK(error.getProperty("description") == "Unexpected JSON response from rserver-openid"); \
  }

TEST_CASE("Token Store (Registration)", "[auth]")
{
   Error error;
   json::Object openIdResponse;

   SECTION("Basic AWS claims are accepted")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": "arn:aws:iam::xxx:role/test",
       "aws_role_session_name": "nobody"
    },
    "id_token": "x",
    "refresh_token": "y"
})__STR_LITERAL"));
      REQUIRE_FALSE(maybeRegisterIdentity(
          "nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));

      // Roles can also be an array.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": ["arn:aws:iam::xxx:role/test"],
       "aws_role_session_name": "nobody"
    },
    "id_token": "x",
    "refresh_token": "y"
})__STR_LITERAL"));
      REQUIRE_FALSE(maybeRegisterIdentity(
          "nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));

      // The session name is optional.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": "arn:aws:iam::xxx:role/test"
    },
    "id_token": "x",
    "refresh_token": "y"
})__STR_LITERAL"));
      REQUIRE_FALSE(maybeRegisterIdentity(
          "nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));

      // The refresh token is optional.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": "arn:aws:iam::xxx:role/test",
       "aws_role_session_name": "nobody"
    },
    "id_token": "x"
})__STR_LITERAL"));
      REQUIRE_FALSE(maybeRegisterIdentity(
          "nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("Responses without AWS claims are accepted")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970"
    },
    "id_token": "x",
    "refresh_token": "y"
})__STR_LITERAL"));
      REQUIRE_FALSE(maybeRegisterIdentity(
          "nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("Custom AWS claim names are accepted")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

      connection->executeStr(
          "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
          "VALUES ('nobody@test.com', 'nobody', '2023-02-14T19:10:20.030951Z')");

      // Test with custom claim names for role ARN and session name
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "custom_role_claim": "arn:aws:iam::xxx:role/custom-test",
       "custom_session_claim": "custom-user"
    },
    "id_token": "x",
    "refresh_token": "y"
})__STR_LITERAL"));
      REQUIRE_FALSE(maybeRegisterIdentity(
          "nobody", openIdResponse, "custom_role_claim", "custom_session_claim", connection));

      // Custom claim name for role ARN as an array
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "my_roles": ["arn:aws:iam::xxx:role/role1", "arn:aws:iam::xxx:role/role2"],
       "my_session": "array-test-user"
    },
    "id_token": "y",
    "refresh_token": "z"
})__STR_LITERAL"));
      REQUIRE_FALSE(maybeRegisterIdentity(
          "nobody", openIdResponse, "my_roles", "my_session", connection));

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("Malformed responses generate errors")
   {
     // Claims are not an object.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": "z",
    "id_token": "x"
})__STR_LITERAL"));
      REQUIRE_MALFORMED(maybeRegisterIdentity(
          "nobody", openIdResponse, "aws_role_arn", "aws_role_session_name"));

      // ID token is not a string.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": "arn:aws:iam::xxx:role/test"
    },
    "id_token": {}
})__STR_LITERAL"));
      REQUIRE_MALFORMED(
          maybeRegisterIdentity("nobody", openIdResponse, "aws_role_arn", "aws_role_session_name"));

      // Refresh token is not a string.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": "arn:aws:iam::xxx:role/test"
    },
    "id_token": "x",
    "refresh_token": {}
})__STR_LITERAL"));
      REQUIRE_MALFORMED(maybeRegisterIdentity(
          "nobody", openIdResponse, "aws_role_arn", "aws_role_session_name"));

      // Roles are not an array or string.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": {}
    },
    "id_token": "x",
    "refresh_token": "y"
})__STR_LITERAL"));
      REQUIRE_MALFORMED(
          maybeRegisterIdentity("nobody", openIdResponse, "aws_role_arn", "aws_role_session_name"));

      // Roles are an array of non-strings.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": [1, 2, 3]
    },
    "id_token": "x",
    "refresh_token": "y"
})__STR_LITERAL"));
      REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse,
                                              "aws_role_arn", "aws_role_session_name"));

      // The session name is not a string.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": "arn:aws:iam::xxx:role/test",
       "aws_role_session_name": {}
    },
    "id_token": "x",
    "refresh_token": "y"
})__STR_LITERAL"));
      REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse,
                                              "aws_role_arn", "aws_role_session_name"));
   }
}

TEST_CASE("Token Store (Valid OAuth Token for Issuer)", "[auth]")
{
   FilePath dbPath;
   REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
   boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

   std::string clientUuid = registerClientAndGetUuid("issuer", "test_client_id", connection);
   REQUIRE_FALSE(clientUuid.empty());

   // Register a token that is expired
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() -
      boost::posix_time::minutes(1);
   REQUIRE_FALSE(registerOAuthToken("nobody", clientUuid, "scope1",
                                    "cf9075bca107d70217d97caa344c8db1",
                                    expiry,
                                    "d78f7c0635c66b4564d13278e5a38480",
                                    connection));

   // We should not get any valid token back
   std::string scope, token;
   bool exists;
   REQUIRE_FALSE(validTokenForIssuer("nobody", "issuer", &token, &scope,
                                     &exists, connection));
   REQUIRE_FALSE(exists);

   // Register a valid token (not expired)
   expiry = boost::posix_time::second_clock::universal_time() +
      boost::posix_time::minutes(60);
   REQUIRE_FALSE(registerOAuthToken("nobody", clientUuid, "scope2",
                                    "872efb02407248b048718f952d9e9f55",
                                    expiry,
                                    "cf9075bca107d70217d97caa344c8db1",
                                    connection));

   // We should get the valid token
   REQUIRE_FALSE(validTokenForIssuer("nobody", "issuer", &token, &scope,
                                     &exists, connection));

   REQUIRE(exists);
   CHECK(scope == "scope2");
   CHECK(token == "872efb02407248b048718f952d9e9f55");
}

TEST_CASE("Token Store (Force Refresh)", "[auth]")
{
   FilePath dbPath;
   REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
   boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

   std::string clientUuid = registerClientAndGetUuid("issuer", "test_client_id", connection);
   REQUIRE_FALSE(clientUuid.empty());

   // Register a token that is valid and NOT close to expiring (60 minutes from now)
   boost::posix_time::ptime futureExpiry = boost::posix_time::second_clock::universal_time() +
      boost::posix_time::minutes(60);
   REQUIRE_FALSE(registerOAuthToken("nobody", clientUuid, "scope",
                                    "original_token_12345",
                                    futureExpiry,
                                    "refresh_token_67890",
                                    connection));

   // Test 1: With forceRefresh=false and a token that's NOT close to expiring,
   // the token should be returned as-is without attempting refresh
   auto tokenResult1 = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "scope",
                                   true /* allowRefresh */,
                                   false /* forceRefresh */,
                                   connection);
   REQUIRE(tokenResult1);
   const OauthToken& tokenData1 = tokenResult1.value();
   REQUIRE(tokenData1.exists);
   CHECK(tokenData1.token == "original_token_12345");
   CHECK(tokenData1.refreshToken == "refresh_token_67890");
   CHECK(tokenData1.expiry == futureExpiry);

   // Test 2: With forceRefresh=true and a token that's NOT close to expiring,
   // it should attempt to refresh. Since we don't have an OAuth client registered,
   // the refresh attempt will fail gracefully and return the original token
   auto tokenResult2 = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "scope",
                                   true /* allowRefresh */,
                                   true /* forceRefresh */,
                                   connection);
   REQUIRE(tokenResult2);
   const OauthToken& tokenData2 = tokenResult2.value();
   REQUIRE(tokenData2.exists);
   // Without a registered OAuth client, the refresh attempt fails and returns original token
   CHECK(tokenData2.token == "original_token_12345");
   CHECK(tokenData2.refreshToken == "refresh_token_67890");
   CHECK(tokenData2.expiry == futureExpiry);

   // Test 3: Register a token that IS close to expiring (3 minutes from now)
   std::string clientUuid2 = registerClientAndGetUuid("issuer2", "test_client_id_2", connection);
   REQUIRE_FALSE(clientUuid2.empty());
   boost::posix_time::ptime nearExpiry = boost::posix_time::second_clock::universal_time() +
      boost::posix_time::minutes(3);
   REQUIRE_FALSE(registerOAuthToken("nobody", clientUuid2, "scope2",
                                    "expiring_token_11111",
                                    nearExpiry,
                                    "refresh_token_22222",
                                    connection));

   // Test 4: With forceRefresh=false and a token that IS close to expiring,
   // it should attempt to refresh (same behavior as forceRefresh=true)
   auto tokenResult3 = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer2"), "scope2",
                                   true /* allowRefresh */,
                                   false /* forceRefresh */,
                                   connection);
   REQUIRE(tokenResult3);
   const OauthToken& tokenData3 = tokenResult3.value();
   REQUIRE(tokenData3.exists);
   // Without a registered OAuth client, refresh attempt fails and returns original token
   CHECK(tokenData3.token == "expiring_token_11111");
   CHECK(tokenData3.refreshToken == "refresh_token_22222");
   CHECK(tokenData3.expiry == nearExpiry);

   // Test 5: With allowRefresh=false, no refresh should be attempted regardless of forceRefresh
   std::string clientUuid3 = registerClientAndGetUuid("issuer3", "test_client_id_3", connection);
   REQUIRE_FALSE(clientUuid3.empty());
   REQUIRE_FALSE(registerOAuthToken("nobody", clientUuid3, "scope3",
                                    "no_refresh_token_99999",
                                    futureExpiry,
                                    "refresh_token_88888",
                                    connection));

   auto tokenResult4 = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer3"), "scope3",
                                   false /* allowRefresh */,
                                   true /* forceRefresh */,
                                   connection);
   REQUIRE(tokenResult4);
   const OauthToken& tokenData4 = tokenResult4.value();
   REQUIRE(tokenData4.exists);
   // allowRefresh=false should prevent any refresh attempt
   CHECK(tokenData4.token == "no_refresh_token_99999");
   CHECK(tokenData4.refreshToken == "refresh_token_88888");
   CHECK(tokenData4.expiry == futureExpiry);

   REQUIRE_FALSE(dbPath.removeIfExists());
}

TEST_CASE("Token Store (RPC Handlers)", "[rpc]")
{
   json::JsonRpcRequest rpcRequest;
   rpcRequest.method = "placeholder";

   http::Request req;
   req.setBody(rpcRequest.toJsonObject().write());

   http::Response resp;
   json::JsonRpcResponse rpcResponse;
   json::Object object, subObject;

   SECTION("Empty requests generate errors")
   {
      req.setBody("");
      handleListAwsRoles("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::InvalidRequest);
      CHECK(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);

      handleSetAwsRoles("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::InvalidRequest);
      CHECK(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);

      handleGetIdToken("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::InvalidRequest);
      CHECK(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);

      handleGetDelegatedAzureToken("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::InvalidRequest);
      CHECK(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);

      handleExchangeOAuthCode("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::InvalidRequest);
      CHECK(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);

      handleDeleteOAuthTokens("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::InvalidRequest);
      CHECK(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);
   }

   SECTION("Malformed requests generate errors")
   {
      json::Array params;
      json::Object kwparams;

      // Wrong number of parameters.
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetDelegatedAzureToken("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      CHECK(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

      req.setBody(rpcRequest.toJsonObject().write());
      handleExchangeOAuthCode("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      CHECK(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      CHECK(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

      req.setBody(rpcRequest.toJsonObject().write());
      handleDeleteOAuthTokens("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      CHECK(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

      // Wrong type for a parameter.
      params.push_back(1); // Not a string.
      rpcRequest.params = params;
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetDelegatedAzureToken("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      CHECK(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

      kwparams["code"] = "";
      kwparams["code_verifier"] = "";
      kwparams["redirect_uri"] = "";
      kwparams["issuer"] = 1; // Not a string.
      rpcRequest.params = json::Array();
      rpcRequest.kwparams = kwparams;
      req.setBody(rpcRequest.toJsonObject().write());
      handleExchangeOAuthCode("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      CHECK(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

      params = json::Array();
      params.push_back("issuer");
      params.push_back(1); // Not a string.
      rpcRequest.params = params;
      rpcRequest.kwparams = json::Object();
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      CHECK(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

      params = json::Array();
      params.push_back(1); // Not a string.
      rpcRequest.params = params;
      rpcRequest.kwparams = json::Object();
      req.setBody(rpcRequest.toJsonObject().write());
      handleDeleteOAuthTokens("testuser", req, &resp);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      CHECK(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);
   }

   SECTION("Unknown users have no AWS roles or tokens")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

      handleListAwsRoles("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(!rpcResponse.result().getBool());

      handleGetIdToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(!rpcResponse.result().getBool());

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("Users can have no AWS roles or tokens")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);
      connection->executeStr(
          "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
          "VALUES ('nobody@test.com', 'nobody', "
          "'2023-02-14T19:10:20.030951Z')");

      handleListAwsRoles("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(!rpcResponse.result().getBool());

      handleGetIdToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(!rpcResponse.result().getBool());

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("Users with registered AWS web identities have AWS roles and tokens")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);
      connection->executeStr(
          "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
          "VALUES ('nobody@test.com', 'nobody', "
          "'2023-02-14T19:10:20.030951Z')");

      boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
         boost::posix_time::minutes(60);
      REQUIRE_FALSE(registerAwsWebIdentity("nobody",
                                           "cf9075bca107d70217d97caa344c8db1",
                                           {"arn:aws:iam::1234567890:role/test"},
                                           "nobody@example.com",
                                           expiry,
                                           "d78f7c0635c66b4564d13278e5a38480",
                                           connection));

      handleListAwsRoles("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());
      std::vector<std::string> roleArns;
      std::string roleSessionName;
      CHECK_FALSE(rpcResponse.getField("role_arns", &roleArns));
      CHECK_FALSE(rpcResponse.getField("role_session_name", &roleSessionName));
      CHECK(roleSessionName == "nobody@example.com");
      REQUIRE(roleArns.size() == 1);
      CHECK(roleArns[0] == "arn:aws:iam::1234567890:role/test");

      handleGetIdToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());
      std::string token, expiryStr;
      CHECK_FALSE(rpcResponse.getField("token", &token));
      CHECK_FALSE(rpcResponse.getField("expiry", &expiryStr));
      CHECK(token == "cf9075bca107d70217d97caa344c8db1");
      CHECK(expiryStr == date_time::format(expiry, date_time::kIso8601Format));

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("Users with email username and registered AWS identities have AWS roles and tokens")
      {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);
      connection->executeStr(
          "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
          "VALUES ('nobody@test.com', 'nobody', "
          "'2023-02-14T19:10:20.030951Z')");

      boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
         boost::posix_time::minutes(60);
      REQUIRE_FALSE(registerAwsWebIdentity("nobody@test.com",
                                           "cf9075bca107d70217d97caa344c8db1",
                                           {"arn:aws:iam::1234567890:role/test"},
                                           "nobody@example.com",
                                           expiry,
                                           "d78f7c0635c66b4564d13278e5a38480",
                                           connection));

      handleListAwsRoles("nobody@test.com", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());
      std::vector<std::string> roleArns;
      std::string roleSessionName;
      CHECK_FALSE(rpcResponse.getField("role_arns", &roleArns));
      CHECK_FALSE(rpcResponse.getField("role_session_name", &roleSessionName));
      CHECK(roleSessionName == "nobody@example.com");
      REQUIRE(roleArns.size() == 1);
      CHECK(roleArns[0] == "arn:aws:iam::1234567890:role/test");

      handleGetIdToken("nobody@test.com", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());
      std::string token, expiryStr;
      CHECK_FALSE(rpcResponse.getField("token", &token));
      CHECK_FALSE(rpcResponse.getField("expiry", &expiryStr));
      CHECK(token == "cf9075bca107d70217d97caa344c8db1");
      CHECK(expiryStr == date_time::format(expiry, date_time::kIso8601Format));

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("Users with only an OIDC token have no AWS roles but do have tokens")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);
      connection->executeStr(
          "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
          "VALUES ('nobody@test.com', 'nobody', "
          "'2023-02-14T19:10:20.030951Z')");

      boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
         boost::posix_time::minutes(60);
      REQUIRE_FALSE(registerIdentityToken("nobody",
                                          "cf9075bca107d70217d97caa344c8db1",
                                          expiry,
                                          "d78f7c0635c66b4564d13278e5a38480",
                                          connection));

      handleListAwsRoles("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(!rpcResponse.result().getBool());

      handleGetIdToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());
      std::string token, expiryStr;
      CHECK_FALSE(rpcResponse.getField("token", &token));
      CHECK_FALSE(rpcResponse.getField("expiry", &expiryStr));
      CHECK(token == "cf9075bca107d70217d97caa344c8db1");
      CHECK(expiryStr == date_time::format(expiry, date_time::kIso8601Format));

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("Users with AWS roles but no tokens have no web identity")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);
      connection->executeStr(
          "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
          "VALUES ('nobody@test.com', 'nobody', "
          "'2023-02-14T19:10:20.030951Z')");

      json::Array roles, params;
      roles.push_back("arn:aws:iam::1234567890:role/test");
      params.push_back("nobody");
      params.push_back(roles);
      rpcRequest.params = params;
      req.setBody(rpcRequest.toJsonObject().write());

      handleSetAwsRoles("root", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());

      rpcRequest.params = json::Array();
      req.setBody(rpcRequest.toJsonObject().write());

      handleListAwsRoles("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(!rpcResponse.result().getBool());

      handleGetIdToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(!rpcResponse.result().getBool());

      // Now, register a token and the web identity should become available.

      boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
         boost::posix_time::minutes(60);
      REQUIRE_FALSE(registerIdentityToken("nobody",
                                          "cf9075bca107d70217d97caa344c8db1",
                                          expiry,
                                          "d78f7c0635c66b4564d13278e5a38480",
                                          connection));

      handleListAwsRoles("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("Root can list AWS roles for other users")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);
      connection->executeStr(
          "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
          "VALUES ('nobody@test.com', 'nobody', "
          "'2023-02-14T19:10:20.030951Z')");

      boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
         boost::posix_time::minutes(60);
      REQUIRE_FALSE(registerAwsWebIdentity("nobody",
                                           "cf9075bca107d70217d97caa344c8db1",
                                           {"arn:aws:iam::1234567890:role/test"},
                                           "nobody@example.com",
                                           expiry,
                                           "d78f7c0635c66b4564d13278e5a38480",
                                           connection));
      json::Array params;
      params.push_back("nobody");
      rpcRequest.params = params;
      req.setBody(rpcRequest.toJsonObject().write());

      handleListAwsRoles("root", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("Root can override and unset existing AWS roles")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);
      connection->executeStr(
          "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
          "VALUES ('nobody@test.com', 'nobody', "
          "'2023-02-14T19:10:20.030951Z')");

      boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
         boost::posix_time::minutes(60);
      REQUIRE_FALSE(registerAwsWebIdentity("nobody",
                                           "cf9075bca107d70217d97caa344c8db1",
                                           {"arn:aws:iam::1234567890:role/test"},
                                           "nobody@example.com",
                                           expiry,
                                           "d78f7c0635c66b4564d13278e5a38480",
                                           connection));

      // modify the roles
      json::Array paramsSet;
      paramsSet.push_back("nobody");
      std::string role = "arn:aws:iam::1234567890:role/test2";
      std::vector<std::string> roleArr = {role};
      paramsSet.push_back(json::toJsonArray(roleArr));
      rpcRequest.params = paramsSet;
      req.setBody(rpcRequest.toJsonObject().write());

      handleSetAwsRoles("root", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());

      // list again
      json::Array params;
      params.push_back("nobody");
      rpcRequest.params = params;
      req.setBody(rpcRequest.toJsonObject().write());

      handleListAwsRoles("root", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());
      std::vector<std::string> arns;
      CHECK_FALSE(rpcResponse.getField("role_arns", &arns));
      CHECK(arns[0] == role);

      // unset the roles
      json::Array paramsEmpty;
      paramsEmpty.push_back("nobody");
      paramsEmpty.push_back(json::Array());
      rpcRequest.params = paramsEmpty;
      req.setBody(rpcRequest.toJsonObject().write());

      handleSetAwsRoles("root", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());

      // list again
      rpcRequest.params = params;
      req.setBody(rpcRequest.toJsonObject().write());

      handleListAwsRoles("root", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      REQUIRE_FALSE(rpcResponse.result().getBool());

      // make sure database record is as we expect
      database::Rowset rows;
      std::string username = "nobody";
      database::Query selectQuery = connection->query(
         "SELECT id_token, token_expiry, refresh_token, aws_role_arn, aws_role_session_name "
         "FROM licensed_users WHERE (user_name = :un OR posix_name = :pn) "
            "AND aws_role_arn IS NOT NULL AND id_token IS NOT NULL")
            .withInput(username).withInput(username);
      Error error = connection->execute(selectQuery, rows);
      bool hasRows = false;
      for (const auto& row : rows)
      {
         CHECK(row.size() == 0);
         hasRows = true;
      }

      REQUIRE_FALSE(hasRows);

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("Users need both an OIDC token and a refresh token to get delegated Azure tokens")
   {
      // This is the public Azure token endpoint, for reference.
      const std::string issuer = "https://login.microsoftonline.com/common/oauth2/token";

      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);
      connection->executeStr(
          "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
          "VALUES ('nobody@test.com', 'nobody', "
          "'2023-02-14T19:10:20.030951Z')");

      json::Array params;
      params.push_back("https://storage.azure.com/");
      rpcRequest.params = params;
      req.setBody(rpcRequest.toJsonObject().write());

      handleGetDelegatedAzureToken("nobody", req, &resp, issuer, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK_FALSE(rpcResponse.result().getBool());

      boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
         boost::posix_time::minutes(60);
      REQUIRE_FALSE(registerIdentityToken("nobody",
                                          "cf9075bca107d70217d97caa344c8db1",
                                          expiry,
                                          std::string(), // No refresh token.
                                          connection));

      handleGetDelegatedAzureToken("nobody", req, &resp, issuer, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK_FALSE(rpcResponse.result().getBool());

      REQUIRE_FALSE(registerIdentityToken("nobody",
                                          "cf9075bca107d70217d97caa344c8db1",
                                          expiry,
                                          "d78f7c0635c66b4564d13278e5a38480",
                                          connection));

      // No token endpoint, so we won't make an actual request.
      handleGetDelegatedAzureToken("nobody", req, &resp, std::string(), connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      json::Object props = object["properties"].getObject();
      CHECK(props["description"].getString() == "No token endpoint provided");

      // Check that Azure resource => scope translation works.
      CHECK(props["scope"].getString() == "https://storage.azure.com/.default");

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("Registered OAuth tokens can be retrieved via RPC")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

      rpcRequest.params = json::Array();
      rpcRequest.params.push_back("issuer");
      rpcRequest.params.push_back("scope");
      req.setBody(rpcRequest.toJsonObject().write());

      // Initially, there should be no token.

      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(!rpcResponse.result().getBool());

      // Now, register a token and it should become available.

      std::string clientUuid = registerClientAndGetUuid("issuer", "test_client_id", connection);
      REQUIRE_FALSE(clientUuid.empty());
      boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
         boost::posix_time::minutes(60);
      REQUIRE_FALSE(registerOAuthToken("nobody", clientUuid, "scope",
                                       "cf9075bca107d70217d97caa344c8db1",
                                       expiry,
                                       "d78f7c0635c66b4564d13278e5a38480",
                                       connection));

      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());

      // We should also be able to query it without a scope.

      rpcRequest.params = json::Array();
      rpcRequest.params.push_back("issuer");
      rpcRequest.params.push_back(""); // Empty scope.
      req.setBody(rpcRequest.toJsonObject().write());

      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());

      // But not with a mismatched scope.

      rpcRequest.params = json::Array();
      rpcRequest.params.push_back("issuer");
      rpcRequest.params.push_back("wrong");
      req.setBody(rpcRequest.toJsonObject().write());

      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK_FALSE(rpcResponse.result().getBool());

      // And we should be able to clear it.

      REQUIRE_FALSE(clearOAuthTokens("nobody", "issuer", connection));

      rpcRequest.params = json::Array();
      rpcRequest.params.push_back("issuer");
      rpcRequest.params.push_back(""); // Empty scope.
      req.setBody(rpcRequest.toJsonObject().write());

      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK_FALSE(rpcResponse.result().getBool());

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("OAuth tokens can be retrieved with object-based params using issuer")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

      // Test with object-based params: {"issuer": "...", "scope": "..."}
      rpcRequest.params = json::Array();
      rpcRequest.kwparams = json::Object();
      rpcRequest.kwparams["issuer"] = "issuer";
      rpcRequest.kwparams["scope"] = "scope";
      req.setBody(rpcRequest.toJsonObject().write());

      // Initially, there should be no token
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(!rpcResponse.result().getBool());

      // Register a token
      std::string clientUuid = registerClientAndGetUuid("issuer", "test_client_id", connection);
      REQUIRE_FALSE(clientUuid.empty());
      boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
         boost::posix_time::minutes(60);
      REQUIRE_FALSE(registerOAuthToken("nobody", clientUuid, "scope",
                                       "token123",
                                       expiry,
                                       "refresh456",
                                       connection));

      // Now it should be available
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());
      std::string token;
      CHECK_FALSE(rpcResponse.getField("access_token", &token));
      CHECK(token == "token123");

      // Test with force_refresh parameter
      rpcRequest.kwparams["force_refresh"] = true;
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());

      // Test with empty scope
      rpcRequest.kwparams["scope"] = "";
      rpcRequest.kwparams.erase("force_refresh");
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());

      // Test with mismatched scope
      rpcRequest.kwparams["scope"] = "wrong";
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK_FALSE(rpcResponse.result().getBool());

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("OAuth tokens can be retrieved with object-based params using UUID")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

      // Register an OAuth client with a UUID
      REQUIRE_FALSE(registerOAuthClient("https://example.com",
                                        "https://example.com/token",
                                        "client_id_123",
                                        "client_secret_456",
                                        TokenEndpointAuthMethod::ClientSecretBasic,
                                        connection));

      // Get the UUID that was generated for this client
      auto clientResult = oauthClient(OauthClientIdentifier::fromIssuer("https://example.com"), connection);
      REQUIRE(clientResult);
      REQUIRE(clientResult.value().exists);
      std::string clientUuid = clientResult.value().integrationUuid;
      CHECK_FALSE(clientUuid.empty());

      // Test with object-based params using UUID: {"uuid": "...", "scope": "..."}
      rpcRequest.params = json::Array();
      rpcRequest.kwparams = json::Object();
      rpcRequest.kwparams["uuid"] = clientUuid;
      rpcRequest.kwparams["scope"] = "read";
      req.setBody(rpcRequest.toJsonObject().write());

      // Initially, there should be no token
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(!rpcResponse.result().getBool());

      // Register a token for this issuer
      boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
         boost::posix_time::minutes(60);
      REQUIRE_FALSE(registerOAuthToken("nobody", clientUuid, "read",
                                       "uuid_token_789",
                                       expiry,
                                       "uuid_refresh_012",
                                       connection));

      // Now it should be available via UUID
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());
      std::string token;
      CHECK_FALSE(rpcResponse.getField("access_token", &token));
      CHECK(token == "uuid_token_789");

      // Test with force_refresh parameter
      rpcRequest.kwparams["force_refresh"] = false;
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(rpcResponse.result().getBool());

      // Test with invalid UUID
      rpcRequest.kwparams["uuid"] = "00000000-0000-0000-0000-000000000000";
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK_FALSE(rpcResponse.result().getBool());

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("OAuth token RPC validates object-based parameters correctly")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

      // Missing issuer and uuid parameters
      rpcRequest.params = json::Array();
      rpcRequest.kwparams = json::Object();
      rpcRequest.kwparams["scope"] = "read";
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      CHECK(object["error"].getObject()["message"].getString().find("Must specify either 'issuer' or 'uuid'") != std::string::npos);

      // Scope is optional - should work without it
      rpcRequest.kwparams = json::Object();
      rpcRequest.kwparams["issuer"] = "issuer";
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.result().isBool());
      CHECK(!rpcResponse.result().getBool()); // No token exists, but request is valid

      // Both issuer and uuid specified
      rpcRequest.kwparams["issuer"] = "issuer";
      rpcRequest.kwparams["uuid"] = "12345678-1234-1234-1234-123456789012";
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      CHECK(object["error"].getObject()["message"].getString().find("Cannot specify both") != std::string::npos);

      // Invalid force_refresh type
      rpcRequest.kwparams = json::Object();
      rpcRequest.kwparams["issuer"] = "issuer";
      rpcRequest.kwparams["scope"] = "read";
      rpcRequest.kwparams["force_refresh"] = "true"; // Should be boolean
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);

      // Invalid issuer type
      rpcRequest.kwparams = json::Object();
      rpcRequest.kwparams["issuer"] = 123; // Should be string
      rpcRequest.kwparams["scope"] = "read";
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);

      // Invalid uuid type
      rpcRequest.kwparams = json::Object();
      rpcRequest.kwparams["uuid"] = 123; // Should be string
      rpcRequest.kwparams["scope"] = "read";
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);

      // Invalid scope type (when provided)
      rpcRequest.kwparams = json::Object();
      rpcRequest.kwparams["issuer"] = "issuer";
      rpcRequest.kwparams["scope"] = 123; // Should be string
      req.setBody(rpcRequest.toJsonObject().write());
      handleGetOAuthToken("nobody", req, &resp, connection);
      REQUIRE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
      REQUIRE(rpcResponse.error().isObject());
      object = rpcResponse.error().getObject();
      CHECK(object["code"].getInt() == json::errc::ExecutionError);
      CHECK(object["error"].getObject()["message"].getString().find("Invalid 'scope' parameter") != std::string::npos);

      REQUIRE_FALSE(dbPath.removeIfExists());
   }
}

TEST_CASE("Token Store (UUID Upgrade)", "[database][integration][sqlite]")
{
   FilePath dbPath;
   REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
   boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

   const boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
      boost::posix_time::minutes(60);
   std::string expiryStr = date_time::format(expiry, date_time::kIso8601Format);

   connection->executeStr(
      "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
      "VALUES ('alice@test.com', 'alice', '2023-02-14T19:10:20.030951Z')");

   connection->executeStr(
      "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
      "VALUES ('bob@test.com', 'bob', '2023-02-14T19:10:20.030951Z')");

   connection->executeStr(
      "INSERT INTO oauth2_clients (issuer, token_url, client_id, client_secret, token_endpoint_auth_method) "
      "VALUES ('https://provider1.com', 'https://provider1.com/token', 'client1', 'secret1', 'client-secret-basic')");

   connection->executeStr(
      "INSERT INTO oauth2_clients (issuer, token_url, client_id, client_secret, token_endpoint_auth_method) "
      "VALUES ('https://provider2.com', 'https://provider2.com/token', 'client2', 'secret2', 'client-secret-post')");

   connection->executeStr(
      "INSERT INTO oauth2_clients (issuer, token_url, client_id, client_secret, token_endpoint_auth_method) "
      "VALUES ('https://provider3.com', 'https://provider3.com/token', 'client3', 'secret3', 'client-secret-basic')");

   database::Query insertToken1 = connection->query(
      "INSERT INTO oauth2_tokens (user_name, issuer, access_token, token_scope, token_expiry, refresh_token) "
      "VALUES ('alice@test.com', 'https://provider1.com', 'token_alice_p1', 'read', :token_expiry, 'refresh_alice_p1')")
      .withInput(expiryStr);
   REQUIRE_FALSE(connection->execute(insertToken1));

   database::Query insertToken2 = connection->query(
      "INSERT INTO oauth2_tokens (user_name, issuer, access_token, token_scope, token_expiry, refresh_token) "
      "VALUES ('alice@test.com', 'https://provider2.com', 'token_alice_p2', 'write', :token_expiry, 'refresh_alice_p2')")
      .withInput(expiryStr);
   REQUIRE_FALSE(connection->execute(insertToken2));

   database::Query insertToken3 = connection->query(
      "INSERT INTO oauth2_tokens (user_name, issuer, access_token, token_scope, token_expiry, refresh_token) "
      "VALUES ('bob@test.com', 'https://provider1.com', 'token_bob_p1', 'read', :token_expiry, 'refresh_bob_p1')")
      .withInput(expiryStr);
   REQUIRE_FALSE(connection->execute(insertToken3));

   SECTION("Clients and tokens initially have no UUIDs")
   {
      database::Rowset clientRows;
      database::Query clientQuery = connection->query(
         "SELECT issuer, uuid FROM oauth2_clients WHERE uuid IS NULL ORDER BY issuer");
      REQUIRE_FALSE(connection->execute(clientQuery, clientRows));

      int nullUuidCount = 0;
      for ([[maybe_unused]] const auto& row : clientRows)
      {
         nullUuidCount++;
      }
      CHECK(nullUuidCount == 3);

      database::Rowset tokenRows;
      database::Query tokenQuery = connection->query(
         "SELECT user_name, issuer, client_uuid FROM oauth2_tokens WHERE client_uuid IS NULL ORDER BY user_name, issuer");
      REQUIRE_FALSE(connection->execute(tokenQuery, tokenRows));

      int nullClientUuidCount = 0;
      for ([[maybe_unused]] const auto& row : tokenRows)
      {
         nullClientUuidCount++;
      }
      CHECK(nullClientUuidCount == 3);
   }

   SECTION("ensureOAuthClientUuids backfills UUIDs for clients and tokens")
   {
      REQUIRE_FALSE(ensureOAuthClientUuids(connection));

      database::Rowset clientRows;
      database::Query clientQuery = connection->query(
         "SELECT issuer, uuid FROM oauth2_clients ORDER BY issuer");
      REQUIRE_FALSE(connection->execute(clientQuery, clientRows));

      std::map<std::string, std::string> issuerToUuid;
      for (const auto& row : clientRows)
      {
         std::string issuer = row.get<std::string>(0);
         std::string uuid = row.get<std::string>(1);

         CHECK_FALSE(uuid.empty());
         CHECK(uuid.length() == 36);
         issuerToUuid[issuer] = uuid;
      }

      CHECK(issuerToUuid.size() == 3);
      CHECK(issuerToUuid.count("https://provider1.com") == 1);
      CHECK(issuerToUuid.count("https://provider2.com") == 1);
      CHECK(issuerToUuid.count("https://provider3.com") == 1);

      CHECK(issuerToUuid["https://provider1.com"] != issuerToUuid["https://provider2.com"]);
      CHECK(issuerToUuid["https://provider1.com"] != issuerToUuid["https://provider3.com"]);
      CHECK(issuerToUuid["https://provider2.com"] != issuerToUuid["https://provider3.com"]);

      database::Rowset tokenRows;
      database::Query tokenQuery = connection->query(
         "SELECT t.user_name, t.issuer, t.client_uuid, c.uuid "
         "FROM oauth2_tokens t "
         "JOIN oauth2_clients c ON t.issuer = c.issuer "
         "ORDER BY t.user_name, t.issuer");
      REQUIRE_FALSE(connection->execute(tokenQuery, tokenRows));

      int matchingUuidCount = 0;
      for (const auto& row : tokenRows)
      {
         std::string tokenClientUuid = row.get<std::string>(2);
         std::string clientUuid = row.get<std::string>(3);

         CHECK_FALSE(tokenClientUuid.empty());
         CHECK(tokenClientUuid == clientUuid);
         matchingUuidCount++;
      }

      CHECK(matchingUuidCount == 3);

      auto clientResult = oauthClient(OauthClientIdentifier::fromIssuer("https://provider1.com"), connection);
      REQUIRE(clientResult);
      REQUIRE(clientResult.value().exists);
      std::string uuid = clientResult.value().integrationUuid;
      CHECK_FALSE(uuid.empty());

      auto tokenResult = oauthToken("alice@test.com",
                                    OauthClientIdentifier::fromUuid(uuid),
                                    "read",
                                    false,
                                    false,
                                    connection);
      REQUIRE(tokenResult);
      const OauthToken& token = tokenResult.value();
      REQUIRE(token.exists);
      CHECK(token.token == "token_alice_p1");
      CHECK(token.scope == "read");
      CHECK(token.integrationUuid == uuid);
   }

   SECTION("Running ensureOAuthClientUuids again is a no-op")
   {
      REQUIRE_FALSE(ensureOAuthClientUuids(connection));

      database::Rowset rowsBefore;
      database::Query queryBefore = connection->query(
         "SELECT issuer, uuid FROM oauth2_clients ORDER BY issuer");
      REQUIRE_FALSE(connection->execute(queryBefore, rowsBefore));

      std::map<std::string, std::string> uuidsBefore;
      for (const auto& row : rowsBefore)
      {
         uuidsBefore[row.get<std::string>(0)] = row.get<std::string>(1);
      }

      REQUIRE_FALSE(ensureOAuthClientUuids(connection));

      database::Rowset rowsAfter;
      database::Query queryAfter = connection->query(
         "SELECT issuer, uuid FROM oauth2_clients ORDER BY issuer");
      REQUIRE_FALSE(connection->execute(queryAfter, rowsAfter));

      std::map<std::string, std::string> uuidsAfter;
      for (const auto& row : rowsAfter)
      {
         uuidsAfter[row.get<std::string>(0)] = row.get<std::string>(1);
      }

      CHECK(uuidsBefore == uuidsAfter);
   }

   REQUIRE_FALSE(dbPath.removeIfExists());
}
