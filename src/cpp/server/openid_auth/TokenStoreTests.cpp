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

void run(boost::shared_ptr<IConnection> connection)
{
   json::Object identity;
   std::string token, refreshToken, tokenUrl, clientId, clientSecret, scope;
   TokenEndpointAuthMethod tokenEndpointAuthMethod;
   boost::posix_time::ptime expiryOut;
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
         scope = "scope";
         CHECK_FALSE(oauthToken("nobody", "issuer", &scope, &token,
                                &refreshToken, &expiryOut, &exists,
                                false, false, connection));
         CHECK_FALSE(exists);
      }

      WHEN("An OAuth token is registered for a user")
      {
         REQUIRE_FALSE(registerOAuthToken("nobody", "issuer", "scope",
                                          "cf9075bca107d70217d97caa344c8db1",
                                          expiry,
                                          "d78f7c0635c66b4564d13278e5a38480",
                                          connection));

         THEN("It will be available for that user and a given scope")
         {
            scope = "scope";
            CHECK_FALSE(oauthToken("nobody", "issuer", &scope, &token,
                                   &refreshToken, &expiryOut, &exists,
                                   false, false, connection));
            REQUIRE(exists);
            CHECK(token == "cf9075bca107d70217d97caa344c8db1");
            CHECK(refreshToken == "d78f7c0635c66b4564d13278e5a38480");
            CHECK(expiryOut == expiry);
         }

         THEN("It will be available for that user under that scope")
         {
            scope = "";
            CHECK_FALSE(oauthToken("nobody", "issuer", &scope, &token,
                                   &refreshToken, &expiryOut, &exists,
                                   false, false, connection));
            REQUIRE(exists);
            CHECK(scope == "scope");
            CHECK(token == "cf9075bca107d70217d97caa344c8db1");
            CHECK(refreshToken == "d78f7c0635c66b4564d13278e5a38480");
            CHECK(expiryOut == expiry);
         }

         THEN("But not under another scope")
         {
            scope = "scope2";
            CHECK_FALSE(oauthToken("nobody", "issuer", &scope, &token,
                                   &refreshToken, &expiryOut, &exists,
                                   false, false, connection));
            REQUIRE_FALSE(exists);
         }

         THEN("It can be replaced for that user")
         {
            CHECK_FALSE(registerOAuthToken("nobody", "issuer", "scope",
                                           "872efb02407248b048718f952d9e9f55",
                                           expiry,
                                           "d78f7c0635c66b4564d13278e5a38480",
                                           connection));
            scope = "scope";
            CHECK_FALSE(oauthToken("nobody", "issuer", &scope, &token,
                                   &refreshToken, &expiryOut, &exists,
                                   false, false, connection));
            REQUIRE(exists);
            CHECK(token == "872efb02407248b048718f952d9e9f55");
         }

         THEN("It can be cleared for that user")
         {
            CHECK_FALSE(clearOAuthTokens("nobody", "issuer", connection));
            scope = "";
            CHECK_FALSE(oauthToken("nobody", "issuer", &scope, &token,
                                   &refreshToken, &expiryOut, &exists,
                                   false, false, connection));
            CHECK_FALSE(exists);
         }
      }

      THEN("Database queries for OAuth2 clients should not error")
      {
         CHECK_FALSE(oauthClient("issuer", &tokenUrl, &clientId, &clientSecret, &tokenEndpointAuthMethod,
                                 &exists, connection));
         CHECK_FALSE(exists);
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
            CHECK_FALSE(oauthClient("issuer", &tokenUrl, &clientId,
                                    &clientSecret, &tokenEndpointAuthMethod, &exists, connection));
            REQUIRE(exists);
            CHECK(tokenUrl == "token_url");
            CHECK(clientId == "cf9075bca107d70217d97caa344c8db1");
            CHECK(clientSecret == "d78f7c0635c66b4564d13278e5a38480");
            CHECK(tokenEndpointAuthMethod == TokenEndpointAuthMethod::ClientSecretPost);
         }

         THEN("It can be replaced for that user")
         {
            REQUIRE_FALSE(registerOAuthClient("issuer",
                                              "token_url2",
                                              "872efb02407248b048718f952d9e9f55",
                                              "cf9075bca107d70217d97caa344c8db1",
                                              TokenEndpointAuthMethod::ClientSecretBasic,
                                              connection));
            CHECK_FALSE(oauthClient("issuer", &tokenUrl, &clientId,
                                    &clientSecret, &tokenEndpointAuthMethod, &exists, connection));
            REQUIRE(exists);
            CHECK(tokenUrl == "token_url2");
            CHECK(clientId == "872efb02407248b048718f952d9e9f55");
            CHECK(clientSecret == "cf9075bca107d70217d97caa344c8db1");
            CHECK(tokenEndpointAuthMethod == TokenEndpointAuthMethod::ClientSecretBasic);
         }
      }
   
      WHEN("Multiple OAuth tokens are registered for a user and issuer")
      {
         REQUIRE_FALSE(registerOAuthToken("noboby", "issuer", "scope1",
                                          "cf9075bca107d70217d97caa344c8db1",
                                          expiry,
                                          "d78f7c0635c66b4564d13278e5a38480",
                                          connection));
         REQUIRE_FALSE(registerOAuthToken("noboby", "issuer", "scope2",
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
      REQUIRE_FALSE(maybeRegisterIdentity("nobody", openIdResponse, connection));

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
      REQUIRE_FALSE(maybeRegisterIdentity("nobody", openIdResponse, connection));

      // The session name is optional.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": "arn:aws:iam::xxx:role/test"
    },
    "id_token": "x",
    "refresh_token": "y"
})__STR_LITERAL"));
      REQUIRE_FALSE(maybeRegisterIdentity("nobody", openIdResponse, connection));

      // The refresh token is optional.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": "arn:aws:iam::xxx:role/test",
       "aws_role_session_name": "nobody"
    },
    "id_token": "x"
})__STR_LITERAL"));
      REQUIRE_FALSE(maybeRegisterIdentity("nobody", openIdResponse, connection));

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
      REQUIRE_FALSE(maybeRegisterIdentity("nobody", openIdResponse, connection));

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("Malformed responses generate errors")
   {
     // Claims are not an object.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": "z",
    "id_token": "x"
})__STR_LITERAL"));
      REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse));

      // ID token is not a string.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": "arn:aws:iam::xxx:role/test"
    },
    "id_token": {}
})__STR_LITERAL"));
      REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse));

      // Refresh token is not a string.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": "arn:aws:iam::xxx:role/test"
    },
    "id_token": "x",
    "refresh_token": {}
})__STR_LITERAL"));
      REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse));

      // Roles are not an array or string.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": {}
    },
    "id_token": "x",
    "refresh_token": "y"
})__STR_LITERAL"));
      REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse));

      // Roles are an array of non-strings.
      REQUIRE_FALSE(openIdResponse.parse(R"__STR_LITERAL({
    "claims": {
       "exp": "1311281970",
       "aws_role_arn": [1, 2, 3]
    },
    "id_token": "x",
    "refresh_token": "y"
})__STR_LITERAL"));
      REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse));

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
      REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse));
   }
}

TEST_CASE("Token Store (Valid OAuth Token for Issuer)", "[auth]")
{
   FilePath dbPath;
   REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
   boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

   // Register a token that is expired
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() -
      boost::posix_time::minutes(1);
   REQUIRE_FALSE(registerOAuthToken("nobody", "issuer", "scope1",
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
   REQUIRE_FALSE(registerOAuthToken("nobody", "issuer", "scope2",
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

   // Register a token that is valid and NOT close to expiring (60 minutes from now)
   boost::posix_time::ptime futureExpiry = boost::posix_time::second_clock::universal_time() +
      boost::posix_time::minutes(60);
   REQUIRE_FALSE(registerOAuthToken("nobody", "issuer", "scope",
                                    "original_token_12345",
                                    futureExpiry,
                                    "refresh_token_67890",
                                    connection));

   std::string scope, token, refreshToken;
   boost::posix_time::ptime expiryOut;
   bool exists;

   // Test 1: With forceRefresh=false and a token that's NOT close to expiring,
   // the token should be returned as-is without attempting refresh
   scope = "scope";
   CHECK_FALSE(oauthToken("nobody", "issuer", &scope, &token,
                          &refreshToken, &expiryOut, &exists,
                          true /* allowRefresh */,
                          false /* forceRefresh */,
                          connection));
   REQUIRE(exists);
   CHECK(token == "original_token_12345");
   CHECK(refreshToken == "refresh_token_67890");
   CHECK(expiryOut == futureExpiry);

   // Test 2: With forceRefresh=true and a token that's NOT close to expiring,
   // it should attempt to refresh. Since we don't have an OAuth client registered,
   // the refresh attempt will fail gracefully and return the original token
   scope = "scope";
   CHECK_FALSE(oauthToken("nobody", "issuer", &scope, &token,
                          &refreshToken, &expiryOut, &exists,
                          true /* allowRefresh */,
                          true /* forceRefresh */,
                          connection));
   REQUIRE(exists);
   // Without a registered OAuth client, the refresh attempt fails and returns original token
   CHECK(token == "original_token_12345");
   CHECK(refreshToken == "refresh_token_67890");
   CHECK(expiryOut == futureExpiry);

   // Test 3: Register a token that IS close to expiring (3 minutes from now)
   boost::posix_time::ptime nearExpiry = boost::posix_time::second_clock::universal_time() +
      boost::posix_time::minutes(3);
   REQUIRE_FALSE(registerOAuthToken("nobody", "issuer2", "scope2",
                                    "expiring_token_11111",
                                    nearExpiry,
                                    "refresh_token_22222",
                                    connection));

   // Test 4: With forceRefresh=false and a token that IS close to expiring,
   // it should attempt to refresh (same behavior as forceRefresh=true)
   scope = "scope2";
   CHECK_FALSE(oauthToken("nobody", "issuer2", &scope, &token,
                          &refreshToken, &expiryOut, &exists,
                          true /* allowRefresh */,
                          false /* forceRefresh */,
                          connection));
   REQUIRE(exists);
   // Without a registered OAuth client, refresh attempt fails and returns original token
   CHECK(token == "expiring_token_11111");
   CHECK(refreshToken == "refresh_token_22222");
   CHECK(expiryOut == nearExpiry);

   // Test 5: With allowRefresh=false, no refresh should be attempted regardless of forceRefresh
   REQUIRE_FALSE(registerOAuthToken("nobody", "issuer3", "scope3",
                                    "no_refresh_token_99999",
                                    futureExpiry,
                                    "refresh_token_88888",
                                    connection));

   scope = "scope3";
   CHECK_FALSE(oauthToken("nobody", "issuer3", &scope, &token,
                          &refreshToken, &expiryOut, &exists,
                          false /* allowRefresh */,
                          true /* forceRefresh */,
                          connection));
   REQUIRE(exists);
   // allowRefresh=false should prevent any refresh attempt
   CHECK(token == "no_refresh_token_99999");
   CHECK(refreshToken == "refresh_token_88888");
   CHECK(expiryOut == futureExpiry);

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

      boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
         boost::posix_time::minutes(60);
      REQUIRE_FALSE(registerOAuthToken("nobody", "issuer", "scope",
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
}
