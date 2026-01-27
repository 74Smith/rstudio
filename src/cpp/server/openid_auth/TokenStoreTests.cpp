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

#include <gtest/gtest.h>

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

// Base test fixture for TokenStore tests that provides common setup/teardown
class TokenStoreTestFixture : public ::testing::Test {
protected:
   // Common variables shared across tests
   boost::shared_ptr<IConnection> connection;
   FilePath dbPath;
   boost::posix_time::ptime expiry;
   json::Object identity;
   std::string token, refreshToken, tokenUrl, clientId, clientSecret, scope;
   boost::posix_time::ptime expiryOut;
   bool exists;

   void SetUp() override {
      // Create a temporary SQLite database for testing
      ASSERT_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      auto connectionResult = initializeSQLiteDatabase(dbPath);
      if (!connectionResult)
      {
         ADD_FAILURE() << "Failed to initialize database: " << connectionResult.error().asString();
         return;
      }
      connection = connectionResult.value();
      
      // Set a common expiry time for tokens (60 minutes from now)
      expiry = boost::posix_time::second_clock::universal_time() +
         boost::posix_time::minutes(60);
      
      // Insert a test user
      connection->executeStr(
          "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
          "VALUES ('nobody@test.com', 'nobody', '2023-02-14T19:10:20.030951Z')");
   }

   void TearDown() override {
      // Remove the temporary database file
      ASSERT_FALSE(dbPath.removeIfExists());
   }
};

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

// Test AWS Web Identity Operations using BDD style
TEST_F(TokenStoreTestFixture, AwsWebIdentityOperations)
{
   // GIVEN: An initialized database connection
   
   // THEN: Database queries for AWS web identities should not error
   EXPECT_FALSE(awsWebIdentity("nobody", &identity, &exists, connection));
   EXPECT_FALSE(exists);

   // WHEN: An AWS web identity is registered for a user
   ASSERT_FALSE(registerAwsWebIdentity("nobody",
                                      // In practice this will be a JWT.
                                      "cf9075bca107d70217d97caa344c8db1",
                                      {"arn:aws:iam::1234567890:role/test"},
                                      "nobody@example.com",
                                      expiry,
                                      "d78f7c0635c66b4564d13278e5a38480",
                                      connection));

   // THEN: It will be available for that user
   EXPECT_FALSE(awsWebIdentity("nobody", &identity, &exists, connection));
   ASSERT_TRUE(exists);
   EXPECT_TRUE(identity["token"].getString() == "cf9075bca107d70217d97caa344c8db1");
   EXPECT_TRUE(identity["role_arns"].getArray()[0].getString() == "arn:aws:iam::1234567890:role/test");
   EXPECT_TRUE(identity["role_session_name"].getString() == "nobody@example.com");
   EXPECT_TRUE(identity["expiry"].getString() == date_time::format(expiry, date_time::kIso8601Format));

   // THEN: It can be replaced for that user
   EXPECT_FALSE(registerAwsWebIdentity("nobody",
                                     "872efb02407248b048718f952d9e9f55",
                                     {
                                       "arn:aws:iam::1234567890:role/test",
                                       "arn:aws:iam::1234567890:role/test2",
                                     },
                                     "nobody@example.com",
                                     expiry,
                                     "d78f7c0635c66b4564d13278e5a38480",
                                     connection));
   EXPECT_FALSE(awsWebIdentity("nobody", &identity, &exists, connection));
   ASSERT_TRUE(exists);
   EXPECT_TRUE(identity["token"].getString() == "872efb02407248b048718f952d9e9f55");
   EXPECT_TRUE(identity["role_arns"].getArray()[1].getString() == "arn:aws:iam::1234567890:role/test2");

   // THEN: It can be updated for that user
   EXPECT_FALSE(updateStoredToken("nobody",
                                 "fc482108938e6fd527eb00817d62561c",
                                 expiry,
                                 "df34a564666dfb5a3a668fa8c0fdb210",
                                 connection));
   EXPECT_FALSE(awsWebIdentity("nobody", &identity, &exists, connection));
   ASSERT_TRUE(exists);
   EXPECT_TRUE(identity["token"].getString() == "fc482108938e6fd527eb00817d62561c");
}

// Test OAuth token operations using BDD style
TEST_F(TokenStoreTestFixture, OAuthTokenOperations)
{
   // GIVEN: An initialized database connection

   // THEN: Database queries for OAuth2 tokens should not error
   auto tokenResult1 = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "scope", false, false, connection);
   ASSERT_TRUE(tokenResult1);
   OauthToken oauthToken1 = tokenResult1.value();
   EXPECT_FALSE(oauthToken1.exists);

   // WHEN: An OAuth token is registered for a user
   std::string clientUuid = registerClientAndGetUuid("issuer", "test_client_id", connection);
   ASSERT_FALSE(clientUuid.empty());
   ASSERT_FALSE(registerOAuthToken("nobody", clientUuid, "scope",
                                  "cf9075bca107d70217d97caa344c8db1",
                                  expiry,
                                  "d78f7c0635c66b4564d13278e5a38480",
                                  connection));

   // THEN: It will be available for that user and a given scope
   auto tokenResult2 = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "scope", false, false, connection);
   ASSERT_TRUE(tokenResult2);
   OauthToken oauthToken2 = tokenResult2.value();
   ASSERT_TRUE(oauthToken2.exists);
   EXPECT_TRUE(oauthToken2.token == "cf9075bca107d70217d97caa344c8db1");
   EXPECT_TRUE(oauthToken2.refreshToken == "d78f7c0635c66b4564d13278e5a38480");
   EXPECT_TRUE(oauthToken2.expiry == expiry);

   // THEN: It will be available for that user under that scope
   auto tokenResult3 = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "", false, false, connection);
   ASSERT_TRUE(tokenResult3);
   OauthToken oauthToken3 = tokenResult3.value();
   ASSERT_TRUE(oauthToken3.exists);
   EXPECT_TRUE(oauthToken3.scope == "scope");
   EXPECT_TRUE(oauthToken3.token == "cf9075bca107d70217d97caa344c8db1");
   EXPECT_TRUE(oauthToken3.refreshToken == "d78f7c0635c66b4564d13278e5a38480");
   EXPECT_TRUE(oauthToken3.expiry == expiry);

   // THEN: But not under another scope
   auto tokenResult4 = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "scope2", false, false, connection);
   ASSERT_TRUE(tokenResult4);
   OauthToken oauthToken4 = tokenResult4.value();
   EXPECT_FALSE(oauthToken4.exists);

   // THEN: It can be replaced for that user
   EXPECT_FALSE(registerOAuthToken("nobody", clientUuid, "scope",
                                 "872efb02407248b048718f952d9e9f55",
                                 expiry,
                                 "d78f7c0635c66b4564d13278e5a38480",
                                 connection));
   auto tokenResult5 = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "scope", false, false, connection);
   ASSERT_TRUE(tokenResult5);
   OauthToken oauthToken5 = tokenResult5.value();
   ASSERT_TRUE(oauthToken5.exists);
   EXPECT_TRUE(oauthToken5.token == "872efb02407248b048718f952d9e9f55");

   // THEN: It can be cleared for that user
   EXPECT_FALSE(clearOAuthTokens("nobody", "issuer", connection));
   auto tokenResult6 = oauthToken("nobody", OauthClientIdentifier::fromIssuer("issuer"), "", false, false, connection);
   ASSERT_TRUE(tokenResult6);
   OauthToken oauthToken6 = tokenResult6.value();
   EXPECT_FALSE(oauthToken6.exists);
}

// Test OAuth client operations using BDD style
TEST_F(TokenStoreTestFixture, OAuthClientOperations)
{
   // GIVEN: An initialized database connection

   // THEN: Database queries for OAuth2 clients should not error
   auto clientResult1 = oauthClient(OauthClientIdentifier::fromIssuer("issuer"), connection);
   ASSERT_TRUE(clientResult1);
   OauthClient client1 = clientResult1.value();
   EXPECT_FALSE(client1.exists);

   // WHEN: An OAuth client is registered for a user
   ASSERT_FALSE(registerOAuthClient("issuer", "token_url",
                                   "cf9075bca107d70217d97caa344c8db1",
                                   "d78f7c0635c66b4564d13278e5a38480",
                                   TokenEndpointAuthMethod::ClientSecretBasic,
                                   connection));

   // THEN: It will be available for that user
   auto clientResult2 = oauthClient(OauthClientIdentifier::fromIssuer("issuer"), connection);
   ASSERT_TRUE(clientResult2);
   OauthClient client2 = clientResult2.value();
   ASSERT_TRUE(client2.exists);
   EXPECT_TRUE(client2.tokenUrl == "token_url");
   EXPECT_TRUE(client2.clientId == "cf9075bca107d70217d97caa344c8db1");
   EXPECT_TRUE(client2.clientSecret == "d78f7c0635c66b4564d13278e5a38480");

   // THEN: It can be replaced for that user
   ASSERT_FALSE(registerOAuthClient("issuer", "token_url2",
                                  "872efb02407248b048718f952d9e9f55",
                                  "cf9075bca107d70217d97caa344c8db1",
                                  TokenEndpointAuthMethod::ClientSecretBasic,
                                  connection));
   auto clientResult3 = oauthClient(OauthClientIdentifier::fromIssuer("issuer"), connection);
   ASSERT_TRUE(clientResult3);
   OauthClient client3 = clientResult3.value();
   ASSERT_TRUE(client3.exists);
   EXPECT_TRUE(client3.tokenUrl == "token_url2");
   EXPECT_TRUE(client3.clientId == "872efb02407248b048718f952d9e9f55");
   EXPECT_TRUE(client3.clientSecret == "cf9075bca107d70217d97caa344c8db1");
}

// Test multiple OAuth tokens using BDD style
TEST_F(TokenStoreTestFixture, MultipleOAuthTokens)
{
   // GIVEN: An initialized database connection

   // WHEN: Multiple OAuth tokens are registered for a user and issuer
   std::string clientUuid = registerClientAndGetUuid("issuer", "test_client_id", connection);
   ASSERT_FALSE(clientUuid.empty());
   ASSERT_FALSE(registerOAuthToken("noboby", clientUuid, "scope1",
                                  "cf9075bca107d70217d97caa344c8db1",
                                  expiry,
                                  "d78f7c0635c66b4564d13278e5a38480",
                                  connection));
   ASSERT_FALSE(registerOAuthToken("noboby", clientUuid, "scope2",
                                  "872efb02407248b048718f952d9e9f55",
                                  expiry,
                                  "cf9075bca107d70217d97caa344c8db1",
                                  connection));

   // THEN: They will be available for that user and issuer
   auto oauthTokensResult = oauthTokens("noboby", "issuer", connection);
   ASSERT_TRUE(oauthTokensResult);
   json::Array tokens = oauthTokensResult.value();
   ASSERT_TRUE(tokens.getSize() == 2);
   json::Object token1 = tokens[0].getObject();
   json::Object token2 = tokens[1].getObject();
   ASSERT_TRUE(token1.hasMember("token_scope"));
   ASSERT_TRUE(token1.hasMember("access_token"));
   ASSERT_TRUE(token1.hasMember("token_expiry"));
   ASSERT_TRUE(token2.hasMember("token_scope"));
   ASSERT_TRUE(token2.hasMember("access_token"));
   ASSERT_TRUE(token2.hasMember("token_expiry"));
   EXPECT_TRUE(token1["token_scope"].getString() == "scope1");
   EXPECT_TRUE(token1["access_token"].getString() == "cf9075bca107d70217d97caa344c8db1");
   EXPECT_TRUE(token1["token_expiry"].getString() == date_time::format(expiry, date_time::kIso8601Format));
   EXPECT_TRUE(token2["token_scope"].getString() == "scope2");
   EXPECT_TRUE(token2["access_token"].getString() == "872efb02407248b048718f952d9e9f55");
   EXPECT_TRUE(token2["token_expiry"].getString() == date_time::format(expiry, date_time::kIso8601Format));
}

} // anonymous namespace

#define REQUIRE_MALFORMED(e) { \
    Error error = e; \
    ASSERT_TRUE(error); \
    EXPECT_TRUE(error.getProperty("description") == "Unexpected JSON response from rserver-openid"); \
  }

// Test that registration works with various AWS claim formats
TEST_F(TokenStoreTestFixture, BasicAwsClaimsAccepted)
{
   Error error;
   json::Object openIdResponse;

   ASSERT_FALSE(openIdResponse.parse(R"__STR_LITERAL({
 "claims": {
    "exp": "1311281970",
    "aws_role_arn": "arn:aws:iam::xxx:role/test",
    "aws_role_session_name": "nobody"
 },
 "id_token": "x",
 "refresh_token": "y"
})__STR_LITERAL"));
   ASSERT_FALSE(maybeRegisterIdentity("nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));

   // Roles can also be an array.
   ASSERT_FALSE(openIdResponse.parse(R"__STR_LITERAL({
 "claims": {
    "exp": "1311281970",
    "aws_role_arn": ["arn:aws:iam::xxx:role/test"],
    "aws_role_session_name": "nobody"
 },
 "id_token": "x",
 "refresh_token": "y"
})__STR_LITERAL"));
   ASSERT_FALSE(maybeRegisterIdentity("nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));

   // The session name is optional.
   ASSERT_FALSE(openIdResponse.parse(R"__STR_LITERAL({
 "claims": {
    "exp": "1311281970",
    "aws_role_arn": "arn:aws:iam::xxx:role/test"
 },
 "id_token": "x",
 "refresh_token": "y"
})__STR_LITERAL"));
   ASSERT_FALSE(maybeRegisterIdentity("nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));

   // The refresh token is optional.
   ASSERT_FALSE(openIdResponse.parse(R"__STR_LITERAL({
 "claims": {
    "exp": "1311281970",
    "aws_role_arn": "arn:aws:iam::xxx:role/test",
    "aws_role_session_name": "nobody"
 },
 "id_token": "x"
})__STR_LITERAL"));
   ASSERT_FALSE(maybeRegisterIdentity("nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));
}

// Test registration of responses without AWS claims
TEST_F(TokenStoreTestFixture, ResponsesWithoutAwsClaims)
{
   Error error;
   json::Object openIdResponse;

   FilePath dbPath;
   ASSERT_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
   auto connectionResult = initializeSQLiteDatabase(dbPath);
   ASSERT_TRUE(connectionResult);
   boost::shared_ptr<IConnection> connection = connectionResult.value();

   ASSERT_FALSE(openIdResponse.parse(R"__STR_LITERAL({
 "claims": {
    "exp": "1311281970"
 },
 "id_token": "x",
 "refresh_token": "y"
})__STR_LITERAL"));
   ASSERT_FALSE(maybeRegisterIdentity("nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));
}

// Test that identities can be registered for multiple users
TEST_F(TokenStoreTestFixture, RegisteredAwsWebIdentities)
{
   json::Object identity;
   bool exists;

   connection->executeStr(
       "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
       "VALUES ('user1@test.com', 'user1', '2023-02-14T19:10:20.030951Z')");
   connection->executeStr(
       "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
       "VALUES ('user2@test.com', 'user2', '2023-02-14T19:10:20.030951Z')");

   // Register AWS web identities for both users
   ASSERT_FALSE(registerAwsWebIdentity("user1",
                                    "token1",
                                    {"arn:aws:iam::1234567890:role/role1"},
                                    "user1@test.com",
                                    expiry,
                                    "refresh1",
                                    connection));
   ASSERT_FALSE(registerAwsWebIdentity("user2",
                                    "token2",
                                    {"arn:aws:iam::1234567890:role/role2"},
                                    "user2@test.com",
                                    expiry,
                                    "refresh2",
                                    connection));

   // Both users should have AWS identities now
   EXPECT_FALSE(awsWebIdentity("user1", &identity, &exists, connection));
   ASSERT_TRUE(exists);
   EXPECT_TRUE(identity["token"].getString() == "token1");
   EXPECT_TRUE(identity["role_arns"].getArray()[0].getString() == "arn:aws:iam::1234567890:role/role1");

   EXPECT_FALSE(awsWebIdentity("user2", &identity, &exists, connection));
   ASSERT_TRUE(exists);
   EXPECT_TRUE(identity["token"].getString() == "token2");
   EXPECT_TRUE(identity["role_arns"].getArray()[0].getString() == "arn:aws:iam::1234567890:role/role2");
}

// Test that users with email usernames can have AWS identities
TEST_F(TokenStoreTestFixture, EmailUsernameWithAwsIdentities)
{
   json::Object identity;
   bool exists;

   // Insert a user with an email as username
   connection->executeStr(
       "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
       "VALUES ('email.user@test.com', 'emailuser', '2023-02-14T19:10:20.030951Z')");

   // Register an AWS identity for the email username user
   ASSERT_FALSE(registerAwsWebIdentity("emailuser",
                                    "emailtoken",
                                    {"arn:aws:iam::1234567890:role/emailrole"},
                                    "email.user@test.com",
                                    expiry,
                                    "emailrefresh",
                                    connection));

   // The email user should have AWS identity
   EXPECT_FALSE(awsWebIdentity("emailuser", &identity, &exists, connection));
   ASSERT_TRUE(exists);
   EXPECT_TRUE(identity["token"].getString() == "emailtoken");
   EXPECT_TRUE(identity["role_arns"].getArray()[0].getString() == "arn:aws:iam::1234567890:role/emailrole");
   EXPECT_TRUE(identity["role_session_name"].getString() == "email.user@test.com");
}

// Test handling of OIDC tokens without AWS roles
TEST_F(TokenStoreTestFixture, OidcTokenWithoutAwsRoles)
{
   json::Object openIdResponse;
   json::Object identity;

   json::JsonRpcRequest rpcRequest;
   rpcRequest.method = "placeholder";

   http::Request req;
   req.setBody(rpcRequest.toJsonObject().write());

   http::Response resp;
   json::JsonRpcResponse rpcResponse;
   json::Object object, subObject;

   connection->executeStr(
            "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
            "VALUES ('nobody@test.com', 'nobody', "
            "'2023-02-14T19:10:20.030951Z')");

   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
      boost::posix_time::minutes(60);
   ASSERT_FALSE(registerIdentityToken("nobody",
                                       "cf9075bca107d70217d97caa344c8db1",
                                       expiry,
                                       "d78f7c0635c66b4564d13278e5a38480",
                                       connection));

   handleListAwsRoles("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_TRUE(!rpcResponse.result().getBool());

   handleGetIdToken("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_TRUE(rpcResponse.result().getBool());
   std::string token, expiryStr;
   ASSERT_FALSE(rpcResponse.getField("token", &token));
   ASSERT_FALSE(rpcResponse.getField("expiry", &expiryStr));
   ASSERT_EQ(token, "cf9075bca107d70217d97caa344c8db1");
   ASSERT_EQ(expiryStr, date_time::format(expiry, date_time::kIso8601Format));
}

// Test error handling for malformed responses
TEST_F(TokenStoreTestFixture, MalformedResponseErrors)
{
   Error error;
   json::Object openIdResponse;

   // Claims are not an object.
   ASSERT_FALSE(openIdResponse.parse(R"__STR_LITERAL({
 "claims": "z",
 "id_token": "x"
})__STR_LITERAL"));
   REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));

   // ID token is not a string.
   ASSERT_FALSE(openIdResponse.parse(R"__STR_LITERAL({
 "claims": {
    "exp": "1311281970",
    "aws_role_arn": "arn:aws:iam::xxx:role/test"
 },
 "id_token": {}
})__STR_LITERAL"));
   REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));

   // Refresh token is not a string.
   ASSERT_FALSE(openIdResponse.parse(R"__STR_LITERAL({
 "claims": {
    "exp": "1311281970",
    "aws_role_arn": "arn:aws:iam::xxx:role/test"
 },
 "id_token": "x",
 "refresh_token": {}
})__STR_LITERAL"));
   REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));

   // Roles are not an array or string.
   ASSERT_FALSE(openIdResponse.parse(R"__STR_LITERAL({
 "claims": {
    "exp": "1311281970",
    "aws_role_arn": {}
 },
 "id_token": "x",
 "refresh_token": "y"
})__STR_LITERAL"));
   REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));

   // Roles are an array of non-strings.
   ASSERT_FALSE(openIdResponse.parse(R"__STR_LITERAL({
 "claims": {
    "exp": "1311281970",
    "aws_role_arn": [1, 2, 3]
 },
 "id_token": "x",
 "refresh_token": "y"
})__STR_LITERAL"));
   REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));

   // The session name is not a string.
   ASSERT_FALSE(openIdResponse.parse(R"__STR_LITERAL({
 "claims": {
    "exp": "1311281970",
    "aws_role_arn": "arn:aws:iam::xxx:role/test",
    "aws_role_session_name": {}
 },
 "id_token": "x",
 "refresh_token": "y"
})__STR_LITERAL"));
   REQUIRE_MALFORMED(maybeRegisterIdentity("nobody", openIdResponse, "aws_role_arn", "aws_role_session_name", connection));
}

// Test retrieving valid OAuth tokens for an issuer
TEST_F(TokenStoreTestFixture, ValidOAuthTokenForIssuer)
{
   std::string clientUuid = registerClientAndGetUuid("issuer", "test_client_id", connection);
   ASSERT_FALSE(clientUuid.empty());

   // Register a token that is expired
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() -
      boost::posix_time::minutes(1);
   ASSERT_FALSE(registerOAuthToken("nobody", clientUuid, "scope1",
                                    "cf9075bca107d70217d97caa344c8db1",
                                    expiry,
                                    "d78f7c0635c66b4564d13278e5a38480",
                                    connection));

   // We should not get any valid token back
   std::string scope, token;
   bool exists;
   ASSERT_FALSE(validTokenForIssuer("nobody", "issuer", &token, &scope,
                                     &exists, connection));
   ASSERT_FALSE(exists);

   // Register a valid token (not expired)
   expiry = boost::posix_time::second_clock::universal_time() +
      boost::posix_time::minutes(60);
   ASSERT_FALSE(registerOAuthToken("nobody", clientUuid, "scope2",
                                    "872efb02407248b048718f952d9e9f55",
                                    expiry,
                                    "cf9075bca107d70217d97caa344c8db1",
                                    connection));

   // We should get the valid token
   ASSERT_FALSE(validTokenForIssuer("nobody", "issuer", &token, &scope,
                                     &exists, connection));

   ASSERT_TRUE(exists);
   EXPECT_TRUE(scope == "scope2");
   EXPECT_TRUE(token == "872efb02407248b048718f952d9e9f55");
}

// Test that OAuth tokens can be retrieved via RPC
TEST_F(TokenStoreTestFixture, RegisteredOAuthTokensCanBeRetrievedViaRpc)
{
   json::JsonRpcRequest rpcRequest;
   rpcRequest.method = "placeholder";

   http::Request req;
   req.setBody(rpcRequest.toJsonObject().write());

   http::Response resp;
   json::JsonRpcResponse rpcResponse;
   json::Object object, subObject;

   rpcRequest.params = json::Array();
   rpcRequest.params.push_back("issuer");
   rpcRequest.params.push_back("scope");
   req.setBody(rpcRequest.toJsonObject().write());

   // Initially, there should be no token.

   handleGetOAuthToken("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_FALSE(rpcResponse.result().getBool());

   // Now, register a token and it should become available.
   std::string clientUuid = registerClientAndGetUuid("issuer", "test_client_id", connection);
   ASSERT_FALSE(clientUuid.empty());
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
      boost::posix_time::minutes(60);
   ASSERT_FALSE(registerOAuthToken("nobody", clientUuid, "scope",
                                    "cf9075bca107d70217d97caa344c8db1",
                                    expiry,
                                    "d78f7c0635c66b4564d13278e5a38480",
                                    connection));

   handleGetOAuthToken("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_TRUE(rpcResponse.result().getBool());

   // We should also be able to query it without a scope.

   rpcRequest.params = json::Array();
   rpcRequest.params.push_back("issuer");
   rpcRequest.params.push_back(""); // Empty scope.
   req.setBody(rpcRequest.toJsonObject().write());

   handleGetOAuthToken("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_TRUE(rpcResponse.result().getBool());

   // But not with a mismatched scope.

   rpcRequest.params = json::Array();
   rpcRequest.params.push_back("issuer");
   rpcRequest.params.push_back("wrong");
   req.setBody(rpcRequest.toJsonObject().write());

   handleGetOAuthToken("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_FALSE(rpcResponse.result().getBool());

   // And we should be able to clear it.

   ASSERT_FALSE(clearOAuthTokens("nobody", "issuer", connection));

   rpcRequest.params = json::Array();
   rpcRequest.params.push_back("issuer");
   rpcRequest.params.push_back(""); // Empty scope.
   req.setBody(rpcRequest.toJsonObject().write());

   handleGetOAuthToken("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_FALSE(rpcResponse.result().getBool());
}

// Test that users with only AWS roles but no tokens have no web identity
TEST_F(TokenStoreTestFixture, UsersWithAwsRolesButNoTokensHaveNoWebIdentity)
{

   json::JsonRpcRequest rpcRequest;
   rpcRequest.method = "placeholder";

   http::Request req;
   req.setBody(rpcRequest.toJsonObject().write());

   http::Response resp;
   json::JsonRpcResponse rpcResponse;
   json::Object object, subObject;

   json::Array roles, params;
   roles.push_back("arn:aws:iam::1234567890:role/test");
   params.push_back("nobody");
   params.push_back(roles);
   rpcRequest.params = params;
   req.setBody(rpcRequest.toJsonObject().write());

   handleSetAwsRoles("root", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_TRUE(rpcResponse.result().getBool());

   rpcRequest.params = json::Array();
   req.setBody(rpcRequest.toJsonObject().write());

   handleListAwsRoles("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_TRUE(!rpcResponse.result().getBool());

   handleGetIdToken("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_TRUE(!rpcResponse.result().getBool());

   // Now, register a token and the web identity should become available.

   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
      boost::posix_time::minutes(60);
   ASSERT_FALSE(registerIdentityToken("nobody",
                                       "cf9075bca107d70217d97caa344c8db1",
                                       expiry,
                                       "d78f7c0635c66b4564d13278e5a38480",
                                       connection));

   handleListAwsRoles("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_TRUE(rpcResponse.result().getBool());

   ASSERT_FALSE(dbPath.removeIfExists());
}

// Test error handling for empty RPC requests
TEST_F(TokenStoreTestFixture, EmptyRequestErrors)
{
   json::JsonRpcRequest rpcRequest;
   rpcRequest.method = "placeholder";

   http::Request req;
   req.setBody("");

   http::Response resp;
   json::JsonRpcResponse rpcResponse;
   json::Object object;

   handleListAwsRoles("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::InvalidRequest);
   EXPECT_TRUE(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);

   handleSetAwsRoles("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::InvalidRequest);
   EXPECT_TRUE(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);

   handleGetIdToken("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::InvalidRequest);
   EXPECT_TRUE(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);

   handleGetDelegatedAzureToken("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::InvalidRequest);
   EXPECT_TRUE(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);

   handleExchangeOAuthCode("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::InvalidRequest);
   EXPECT_TRUE(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);

   handleDeleteOAuthTokens("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::InvalidRequest);
   EXPECT_TRUE(object["message"].getString().find("Invalid json-rpc request") != std::string::npos);
}

// Test error handling for malformed RPC requests
TEST_F(TokenStoreTestFixture, MalformedRequestErrors)
{
   json::JsonRpcRequest rpcRequest;
   rpcRequest.method = "placeholder";

   http::Request req;
   http::Response resp;
   json::JsonRpcResponse rpcResponse;
   json::Object object;
   json::Array params;
   json::Object kwparams;

   // Wrong number of parameters.
   req.setBody(rpcRequest.toJsonObject().write());
   handleGetDelegatedAzureToken("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::ExecutionError);
   EXPECT_TRUE(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

   req.setBody(rpcRequest.toJsonObject().write());
   handleExchangeOAuthCode("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::ExecutionError);
   EXPECT_TRUE(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

   req.setBody(rpcRequest.toJsonObject().write());
   handleGetOAuthToken("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::ExecutionError);
   EXPECT_TRUE(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

   req.setBody(rpcRequest.toJsonObject().write());
   handleDeleteOAuthTokens("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::ExecutionError);
   EXPECT_TRUE(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

   // Wrong type for a parameter.
   params.push_back(1); // Not a string.
   rpcRequest.params = params;
   req.setBody(rpcRequest.toJsonObject().write());
   handleGetDelegatedAzureToken("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::ExecutionError);
   EXPECT_TRUE(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

   kwparams["code"] = "";
   kwparams["code_verifier"] = "";
   kwparams["redirect_uri"] = "";
   kwparams["issuer"] = 1; // Not a string.
   rpcRequest.params = json::Array();
   rpcRequest.kwparams = kwparams;
   req.setBody(rpcRequest.toJsonObject().write());
   handleExchangeOAuthCode("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::ExecutionError);
   EXPECT_TRUE(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

   params = json::Array();
   params.push_back("issuer");
   params.push_back(1); // Not a string.
   rpcRequest.params = params;
   rpcRequest.kwparams = json::Object();
   req.setBody(rpcRequest.toJsonObject().write());
   handleGetOAuthToken("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::ExecutionError);
   EXPECT_TRUE(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);

   params = json::Array();
   params.push_back(1); // Not a string.
   rpcRequest.params = params;
   rpcRequest.kwparams = json::Object();
   req.setBody(rpcRequest.toJsonObject().write());
   handleDeleteOAuthTokens("testuser", req, &resp);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.error().isObject());
   object = rpcResponse.error().getObject();
   EXPECT_TRUE(object["code"].getInt() == json::errc::ExecutionError);
   EXPECT_TRUE(object["error"].getObject()["message"].getString().find("Protocol error") != std::string::npos);
}

// Test that unknown users have no roles
TEST_F(TokenStoreTestFixture, UnknownUsersNoRoles)
{
   json::JsonRpcRequest rpcRequest;
   rpcRequest.method = "placeholder";

   http::Request req;
   req.setBody(rpcRequest.toJsonObject().write());

   http::Response resp;
   json::JsonRpcResponse rpcResponse;

   handleListAwsRoles("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   EXPECT_TRUE(!rpcResponse.result().getBool());

   handleGetIdToken("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   EXPECT_TRUE(!rpcResponse.result().getBool());
}

// Test handling of users with no roles
TEST_F(TokenStoreTestFixture, UsersWithNoRoles)
{
   json::JsonRpcRequest rpcRequest;
   rpcRequest.method = "placeholder";

   http::Request req;
   req.setBody(rpcRequest.toJsonObject().write());

   http::Response resp;
   json::JsonRpcResponse rpcResponse;
   connection->executeStr(
       "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
       "VALUES ('nobody@test.com', 'nobody', "
       "'2023-02-14T19:10:20.030951Z')");

   handleListAwsRoles("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   EXPECT_TRUE(!rpcResponse.result().getBool());

   handleGetIdToken("nobody", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   EXPECT_TRUE(!rpcResponse.result().getBool());
}

// Test that root can list AWS roles for other users
TEST_F(TokenStoreTestFixture, RootCanListAwsRolesForOtherUsers)
{
   json::JsonRpcRequest rpcRequest;
   rpcRequest.method = "placeholder";

   http::Request req;
   req.setBody(rpcRequest.toJsonObject().write());

   http::Response resp;
   json::JsonRpcResponse rpcResponse;

   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
   boost::posix_time::minutes(60);
   ASSERT_FALSE(registerAwsWebIdentity("nobody",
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
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_TRUE(rpcResponse.result().getBool());
}

// Test that root can override and unset existing AWS roles
TEST_F(TokenStoreTestFixture, RootCanOverrideAndUnsetExistingAwsRoles)
{
   json::JsonRpcRequest rpcRequest;
   rpcRequest.method = "placeholder";

   http::Request req;
   http::Response resp;
   json::JsonRpcResponse rpcResponse;

   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() +
   boost::posix_time::minutes(60);
   ASSERT_FALSE(registerAwsWebIdentity("nobody",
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
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_TRUE(rpcResponse.result().getBool());

   // list again
   json::Array params;
   params.push_back("nobody");
   rpcRequest.params = params;
   req.setBody(rpcRequest.toJsonObject().write());

   handleListAwsRoles("root", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_TRUE(rpcResponse.result().getBool());
   std::vector<std::string> arns;
   ASSERT_FALSE(rpcResponse.getField("role_arns", &arns));
   ASSERT_TRUE(arns[0] == role);

   // unset the roles
   json::Array paramsEmpty;
   paramsEmpty.push_back("nobody");
   paramsEmpty.push_back(json::Array());
   rpcRequest.params = paramsEmpty;
   req.setBody(rpcRequest.toJsonObject().write());

   handleSetAwsRoles("root", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_TRUE(rpcResponse.result().getBool());

   // list again
   rpcRequest.params = params;
   req.setBody(rpcRequest.toJsonObject().write());

   handleListAwsRoles("root", req, &resp, connection);
   ASSERT_TRUE(json::JsonRpcResponse::parse(resp.body(), &rpcResponse));
   ASSERT_TRUE(rpcResponse.result().isBool());
   ASSERT_FALSE(rpcResponse.result().getBool());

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
      ASSERT_TRUE(row.size() == 0);
      hasRows = true;
   }

   ASSERT_FALSE(hasRows);
}
