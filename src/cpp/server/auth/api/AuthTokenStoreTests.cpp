/*
 * AuthTokenStoreTests.cpp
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

#include <core/http/Request.hpp>
#include <core/Database.hpp>
#include <core/DateTime.hpp>
#include <core/system/Crypto.hpp>

#include <server/auth/api/AuthTokenStore.hpp>

#include "../../ServerDatabaseTests.hpp"


using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace rstudio::server::test;
using namespace boost::posix_time;
using namespace rstudio::server::auth::api;

namespace rstudio {
namespace server {
namespace auth {
namespace api {

namespace {

static constexpr const char* kSelectFromKeyQuery =
    "SELECT key, name, created, expires, last_used, access_level, permission "
    "FROM user_service_tokens WHERE key = :val";

boost::shared_ptr<IConnection> getDatabaseConnection()
{
   static boost::filesystem::path tempPath =
       boost::filesystem::temp_directory_path();
   static FilePath dbPath =
       FilePath(boost::filesystem::canonical(tempPath).string())
           .completeChildPath("token-store-test.sqlite");
   static auto connectionResult = initializeSQLiteDatabase(dbPath);
   EXPECT_TRUE(connectionResult);
   static boost::shared_ptr<IConnection> connection = connectionResult.value();
   return connection;
}

void createRequest(http::Request& inRequest,
                   const std::string& token,
                   std::string method)
{
   http::Request request;
   request.setMethod(method);
   request.setHeader("Authorization", "Bearer " + token);
   inRequest.assign(request);
}

void validateToken(const Token& token,
                   const std::string& key,
                   const std::string& name,
                   Scope scope,
                   bool isHashed,
                   bool isEphemeral,
                   ptime expiry,
                   ptime now)
{
   EXPECT_TRUE(token.key == key);
   EXPECT_TRUE(token.name == name);
   EXPECT_TRUE(token.identity == key.substr(0, 4));
   EXPECT_TRUE(token.scope.permission == scope.permission);
   EXPECT_TRUE(token.scope.accessLevel == scope.accessLevel);
   EXPECT_TRUE(token.isHashed == isHashed);
   EXPECT_TRUE(token.isEphemeral == isEphemeral);
   EXPECT_TRUE(token.expiry == expiry);
   // check that created and lastUsed are within 1 second of now
   EXPECT_TRUE((token.created >= now && token.created <= now + time_duration(0, 0, 1)));
   EXPECT_TRUE((token.lastUsed >= now && token.lastUsed <= now + time_duration(0, 0, 1)));
}

void cleanupDb()
{
   auto connection = getDatabaseConnection();
   connection->executeStr("DELETE FROM user_service_tokens");
}

const RowsetIterator getRowFromKey(Rowset& rows, const std::string& key)
{
   for (auto it = rows.begin(); it != rows.end(); ++it)
   {
      if (it->get<std::string>(TokenColumn::KEY) == key)
         return it;
   }
   return rows.end();
}

void validateDatabaseToken(const Token& validToken, Rowset& rows)
{
   auto rowIt = getRowFromKey(rows, validToken.key);
   EXPECT_TRUE(rowIt != rows.end());
   EXPECT_TRUE(rowIt->get<std::string>(TokenColumn::KEY) == validToken.key);
   EXPECT_TRUE(static_cast<Permission>(rowIt->get<int>(
                   TokenColumn::PERMISSION)) == validToken.scope.permission);
   EXPECT_TRUE(static_cast<AccessLevel>(rowIt->get<int>(
                   TokenColumn::ACCESS_LEVEL)) == validToken.scope.accessLevel);
   EXPECT_TRUE(rowIt->get<std::string>(TokenColumn::NAME) == validToken.name);
   ptime created;
   date_time::parseUtcTimeFromIso8601String(
       rowIt->get<std::string>(TokenColumn::CREATED), &created);
   EXPECT_TRUE(created == validToken.created);
   ptime lastUsed;
   date_time::parseUtcTimeFromIso8601String(
       rowIt->get<std::string>(TokenColumn::LAST_USED), &lastUsed);
   EXPECT_TRUE(lastUsed == validToken.lastUsed);
   ptime expiryTime;
   date_time::parseUtcTimeFromIso8601String(
       rowIt->get<std::string>(TokenColumn::EXPIRES), &expiryTime);
   EXPECT_TRUE(expiryTime == validToken.expiry);
}

void expectTokenExistsInDb(const Token& token)
{
   auto connection = getDatabaseConnection();
   Query query = connection->query(kSelectFromKeyQuery).withInput(token.key);
   Rowset rows;
   auto result = connection->execute(query, rows);
   EXPECT_FALSE(result);
   validateDatabaseToken(token, rows);
}

void expectTokenDoesNotExistInDb(const std::string& key)
{
   auto connection = getDatabaseConnection();
   Query query = connection->query(kSelectFromKeyQuery).withInput(key);
   Rowset rows;
   auto result = connection->execute(query, rows);
   EXPECT_FALSE(result);
   const auto row = getRowFromKey(rows, key);
   EXPECT_TRUE(row == rows.end());
}

} // anonymous namespace


TEST(AuthTokenStoreTest, GenerateTokenCreatesToken)
{
   auto result = AuthTokenStore::generateToken();
   EXPECT_TRUE(result);
   EXPECT_EQ(result.value().size(), 32U);
}


TEST(AuthTokenStoreTest, CanAddTokenWithReadScope)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   auto now = second_clock::universal_time();
   auto expiry = now + time_duration(1, 0, 0);
   const std::string key = "test";
   const std::string hashedKey = AuthTokenStore::hashToken(key).value();
   const auto addTokenResult = tokenStore.addValidToken(
       key, {Permission::READ, AccessLevel::USER}, expiry, key);
   EXPECT_TRUE(addTokenResult);
   EXPECT_EQ(addTokenResult.value(), key);
   const auto tokens = tokenStore.getTokens();
   EXPECT_EQ(tokens.size(), 1U);
   const auto& token = tokens.at(hashedKey);

   validateToken(token,
                 hashedKey,
                 key,
                 {Permission::READ, AccessLevel::USER},
                 true,
                 false,
                 expiry,
                 now);

   expectTokenExistsInDb(token);
}


TEST(AuthTokenStoreTest, CanAddTokenWithWriteScope)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   auto now = second_clock::universal_time();
   auto expiry = now + time_duration(1, 0, 0);
   const std::string key = "test";
   const std::string hashedKey = AuthTokenStore::hashToken(key).value();
   const auto addTokenResult = tokenStore.addValidToken(
       key, {Permission::WRITE, AccessLevel::USER}, expiry, key);
   EXPECT_TRUE(addTokenResult);
   EXPECT_EQ(addTokenResult.value(), key);
   const auto tokens = tokenStore.getTokens();
   EXPECT_EQ(tokens.size(), 1U);
   const auto& token = tokens.at(hashedKey);

   validateToken(token,
                 hashedKey,
                 key,
                 {Permission::WRITE, AccessLevel::USER},
                 true,
                 false,
                 expiry,
                 now);
   expectTokenExistsInDb(token);
}


TEST(AuthTokenStoreTest, CanAddEphemeralToken)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   auto now = second_clock::universal_time();
   auto expiry = now + time_duration(1, 0, 0);
   const std::string key = "test";
   const std::string hashedKey = AuthTokenStore::hashToken(key).value();
   const auto result = tokenStore.addValidToken(
       key, {Permission::READ, AccessLevel::USER}, expiry, key, true, true);
   EXPECT_TRUE(result);
   const auto tokens = tokenStore.getTokens();
   EXPECT_EQ(tokens.size(), 1U);
   const auto& token = tokens.at(hashedKey);

   validateToken(token,
                 hashedKey,
                 key,
                 {Permission::READ, AccessLevel::USER},
                 true,
                 true,
                 expiry,
                 now);
   expectTokenDoesNotExistInDb(hashedKey);
}


TEST(AuthTokenStoreTest, UnableToAddNonHashedNonEphemeralWriteToken)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   auto now = second_clock::universal_time();
   auto expiry = now + time_duration(1, 0, 0);
   EXPECT_FALSE(
       tokenStore.addValidToken("test",
                                {Permission::WRITE, AccessLevel::USER},
                                expiry,
                                "test",
                                false,
                                false));
}


TEST(AuthTokenStoreTest, CanAddNonHashedNonEphemeralReadToken)
{
   AuthTokenStore tokenStore(getDatabaseConnection);
   auto now = second_clock::universal_time();
   auto expiry = now + time_duration(1, 0, 0);
   EXPECT_TRUE(
       tokenStore.addValidToken("test",
                                {Permission::READ, AccessLevel::USER},
                                expiry,
                                "test",
                                false,
                                false));
}


TEST(AuthTokenStoreTest, TokenStoreGeneratesTokenKeyIfNoneProvided)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   auto now = second_clock::universal_time();
   auto expiry = now + time_duration(1, 0, 0);
   const std::string key = "test";
   const auto addTokenResult = tokenStore.addValidToken(
       key, {Permission::WRITE, AccessLevel::USER}, expiry);
   EXPECT_TRUE(addTokenResult);
   const auto tokenValue = addTokenResult.value();
   const auto hashedTokenValue =
       AuthTokenStore::hashToken(tokenValue).value();
   EXPECT_EQ(addTokenResult.value().size(), 32U);
   const auto tokens = tokenStore.getTokens();
   EXPECT_EQ(tokens.size(), 1U);
   const auto& token = tokens.begin()->second;

   validateToken(token,
                 hashedTokenValue,
                 key,
                 {Permission::WRITE, AccessLevel::USER},
                 true,
                 false,
                 expiry,
                 now);
   expectTokenExistsInDb(token);
}


TEST(AuthTokenStoreTest, UnableToAddTwoTokensWithSameKey)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   auto now = second_clock::universal_time();
   auto expiry = now + time_duration(1, 0, 0);
   const std::string key = "test";
   auto addTokenResult = tokenStore.addValidToken(
       key, {Permission::READ, AccessLevel::USER}, expiry, key, false);
   EXPECT_TRUE(addTokenResult);

   addTokenResult = tokenStore.addValidToken(
       key, {Permission::READ, AccessLevel::USER}, expiry, key, false);
   EXPECT_FALSE(addTokenResult);
   // The original key should be returned in the error
   EXPECT_EQ(addTokenResult.error().getProperty("token"), key);

   const auto tokens = tokenStore.getTokens();
   EXPECT_EQ(tokens.size(), 1U);
   const auto& token = tokens.at(key);

   validateToken(token,
                 key,
                 key,
                 {Permission::READ, AccessLevel::USER},
                 false,
                 false,
                 expiry,
                 now);
   expectTokenExistsInDb(token);
}


TEST(AuthTokenStoreTest, CanAddNonHashedToken)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   auto now = second_clock::universal_time();
   auto expiry = now + time_duration(1, 0, 0);
   const std::string key = "test";
   tokenStore.addValidToken(
       key, {Permission::READ, AccessLevel::USER}, expiry, key, false, true);
   const auto tokens = tokenStore.getTokens();
   EXPECT_EQ(tokens.size(), 1U);
   const auto& token = tokens.at(key);

   validateToken(token,
                 "test",
                 "test",
                 {Permission::READ, AccessLevel::USER},
                 false,
                 true,
                 expiry,
                 now);

   expectTokenDoesNotExistInDb(key);
}


TEST(AuthTokenStoreTest, TokenExistsInDbButNotTokenStore)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   auto now = second_clock::universal_time();
   auto expiry = now + time_duration(1, 0, 0);
   const std::string key = "test";
   {
      AuthTokenStore tokenStore(getDatabaseConnection);
      const auto addTokenResult = tokenStore.addValidToken(
          key, {Permission::READ, AccessLevel::USER}, expiry, key, false);
      EXPECT_TRUE(addTokenResult);
      expectTokenExistsInDb(tokenStore.getTokens().at(key));
   }

   auto tokens = tokenStore.getTokens();
   EXPECT_EQ(tokens.size(), 0U);
   const auto addTokenResult = tokenStore.addValidToken(
       key, {Permission::READ, AccessLevel::USER}, expiry, key, false);
   EXPECT_FALSE(addTokenResult);
   EXPECT_EQ(addTokenResult.error().getProperty("token"), key);

   tokens = tokenStore.getTokens();
   EXPECT_EQ(tokens.size(), 1U);
   const auto& token = tokens.at(key);
   validateToken(token,
                 key,
                 key,
                 {Permission::READ, AccessLevel::USER},
                 true,
                 false,
                 expiry,
                 now);
}


TEST(AuthTokenStoreTest, TokenWithNoExpiry)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   auto now = second_clock::universal_time();
   const std::string key = "test";
   const std::string hashedKey = AuthTokenStore::hashToken(key).value();
   const auto addTokenResult = tokenStore.addValidToken(
       key, {Permission::READ, AccessLevel::USER}, not_a_date_time, key);
   EXPECT_TRUE(addTokenResult);
   const auto tokens = tokenStore.getTokens();
   EXPECT_EQ(tokens.size(), 1U);
   const auto& token = tokens.at(hashedKey);

   validateToken(token,
                 hashedKey,
                 key,
                 {Permission::READ, AccessLevel::USER},
                 true,
                 false,
                 not_a_date_time,
                 now);

   expectTokenExistsInDb(token);
}


TEST(AuthTokenStoreTest, RevokeToken)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   auto now = second_clock::universal_time();
   auto expiry = now + time_duration(1, 0, 0);
   const std::string key = "test";
   const std::string hashedKey = AuthTokenStore::hashToken(key).value();
   const auto addTokenResult = tokenStore.addValidToken(
       key, {Permission::READ, AccessLevel::USER}, expiry, key);
   EXPECT_TRUE(addTokenResult);

   const auto& token = tokenStore.getTokens().at(hashedKey);

   validateToken(token,
                 hashedKey,
                 key,
                 {Permission::READ, AccessLevel::USER},
                 true,
                 false,
                 expiry,
                 now);
   expectTokenExistsInDb(token);

   tokenStore.revokeToken(key);
   const auto tokens = tokenStore.getTokens();
   EXPECT_EQ(tokens.size(), 0U);

   expectTokenDoesNotExistInDb(hashedKey);
}


TEST(AuthTokenStoreTest, MultipleTokensCanBeAdded)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   auto now = second_clock::universal_time();
   auto expiry = now + time_duration(1, 0, 0);
   const std::string key1 = "test1";
   const std::string hashedKey1 = AuthTokenStore::hashToken(key1).value();
   const std::string key2 = "test2";
   const std::string hashedKey2 = AuthTokenStore::hashToken(key2).value();
   auto addTokenResult = tokenStore.addValidToken(
       key1, {Permission::READ, AccessLevel::USER}, expiry, key1);
   EXPECT_TRUE(addTokenResult);
   addTokenResult = tokenStore.addValidToken(
       key2, {Permission::WRITE, AccessLevel::USER}, expiry, key2);
   EXPECT_TRUE(addTokenResult);
   const auto tokens = tokenStore.getTokens();

   const auto& token = tokens.at(hashedKey1);
   validateToken(token,
                 hashedKey1,
                 key1,
                 {Permission::READ, AccessLevel::USER},
                 true,
                 false,
                 expiry,
                 now);

   const auto& token2 = tokens.at(hashedKey2);
   validateToken(token2,
                 hashedKey2,
                 key2,
                 {Permission::WRITE, AccessLevel::USER},
                 true,
                 false,
                 expiry,
                 now);

   expectTokenExistsInDb(token);
   expectTokenExistsInDb(token2);
}


TEST(AuthTokenStoreTest, GetRequestWithReadScopedTokenIsValid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const std::string key = "test";
   const auto tokenResult = tokenStore.addValidToken(
       key, {Permission::READ, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   createRequest(request, token, "GET");

   EXPECT_TRUE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, GetRequestWithWriteScopedTokenIsValid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const auto tokenResult = tokenStore.addValidToken(
       "test", {Permission::WRITE, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   createRequest(request, token, "GET");

   EXPECT_TRUE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, PostRequestWithWriteScopedTokenIsValid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const auto tokenResult = tokenStore.addValidToken(
       "test", {Permission::WRITE, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   createRequest(request, token, "POST");

   EXPECT_TRUE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, PostRequestWithReadScopedTokenIsInvalid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const std::string name = "test";
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::READ, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   createRequest(request, token, "POST");

   EXPECT_FALSE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, DeleteRequestWithWriteScopedTokenIsValid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const std::string name = "test";
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::WRITE, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   createRequest(request, token, "DELETE");

   EXPECT_TRUE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, DeleteRequestWithReadScopedTokenIsInvalid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const std::string name = "test";
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::READ, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   createRequest(request, token, "DELETE");

   EXPECT_FALSE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, PutRequestWithWriteScopedTokenIsValid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const std::string name = "test";
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::WRITE, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   createRequest(request, token, "PUT");

   EXPECT_TRUE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, PutRequestWithReadScopedTokenIsInvalid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const std::string name = "test";
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::READ, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   createRequest(request, token, "PUT");

   EXPECT_FALSE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, PatchRequestWithWriteScopedTokenIsValid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const std::string name = "test";
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::WRITE, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   createRequest(request, token, "PATCH");

   EXPECT_TRUE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, PatchRequestWithReadScopedTokenIsInvalid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const std::string name = "test";
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::READ, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   createRequest(request, token, "PATCH");

   EXPECT_FALSE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, RequestWithTokenInDbButNotTokenStore)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   std::string token;
   {
      AuthTokenStore tokenStore(getDatabaseConnection);
      boost::posix_time::ptime now =
          boost::posix_time::second_clock::universal_time();
      boost::posix_time::ptime expiry =
          now + boost::posix_time::time_duration(1, 0, 0);
      const std::string key = "test";
      const auto tokenResult = tokenStore.addValidToken(
          key, {Permission::READ, AccessLevel::USER}, expiry);
      EXPECT_TRUE(tokenResult);
      token = tokenResult.value();
   }

   auto tokens = tokenStore.getTokens();
   EXPECT_EQ(tokens.size(), 0U);

   http::Request request;
   createRequest(request, token, "GET");

   EXPECT_TRUE(tokenStore.validateRequest(request));
   tokens = tokenStore.getTokens();
   EXPECT_EQ(tokens.size(), 1U);
}


TEST(AuthTokenStoreTest, RequestWithExpiredTokenIsInvalid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now - boost::posix_time::time_duration(1, 0, 0);
   const std::string name = "test";
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::READ, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   createRequest(request, token, "GET");

   EXPECT_FALSE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, RequestWithNoAuthorizationHeaderIsInvalid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const std::string name = "test";
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::READ, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   request.setMethod("GET");

   EXPECT_FALSE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, RequestWithRevokedTokenIsInvalid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const std::string name = "test";
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::READ, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();
   tokenStore.revokeToken(name);

   http::Request request;
   createRequest(request, token, "GET");

   EXPECT_FALSE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, RequestForShadowPasswordWithUserAccessLevelIsInvalid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const std::string name = "test";
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::READ, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   createRequest(request, token, "GET");
   request.setUri("http://localhost:8787/scim/"
                  "v2?attributes=urn:rstudio:params:scim:schemas:extension:"
                  "workbench:1.0:User:shadowPassword");

   EXPECT_FALSE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, RequestForShadowPasswordWithAdminAccessLevelIsValid)
{
   cleanupDb();

   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const std::string name = "test";
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::READ, AccessLevel::ADMIN}, expiry);
   EXPECT_TRUE(tokenResult);
   const auto token = tokenResult.value();

   http::Request request;
   createRequest(request, token, "GET");
   request.setUri("http://localhost:8787/scim/"
                  "v2?attributes=urn:rstudio:params:scim:schemas:extension:"
                  "workbench:1.0:User:shadowPassword");

   EXPECT_TRUE(tokenStore.validateRequest(request));
}


TEST(AuthTokenStoreTest, TokensAreLoadedFromDatabase)
{
   cleanupDb();

   const std::string name = "test";
   std::string hashedKey;

   {
      AuthTokenStore tokenStore(getDatabaseConnection);
      boost::posix_time::ptime now =
          boost::posix_time::second_clock::universal_time();
      boost::posix_time::ptime expiry =
          now + boost::posix_time::time_duration(1, 0, 0);
      const auto tokenResult = tokenStore.addValidToken(
          name, {Permission::READ, AccessLevel::USER}, expiry);
      EXPECT_TRUE(tokenResult);
      const auto tokenKey = tokenResult.value();
      hashedKey = AuthTokenStore::hashToken(tokenKey).value();
      const auto tokens = tokenStore.getTokens();
      EXPECT_EQ(tokens.size(), 1U);
      const auto& token = tokens.at(hashedKey);
      expectTokenExistsInDb(token);
   }
   {
      AuthTokenStore tokenStore(getDatabaseConnection);
      const auto tokens = tokenStore.getTokens();
      EXPECT_EQ(tokens.size(), 1U);
      EXPECT_EQ(tokens.at(hashedKey).key, hashedKey);
   }
}


TEST(AuthTokenStoreTest, IsTokenEphemeralReturnsTrueForEphemeralTokens)
{
   cleanupDb();

   const std::string name = "test";
   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::READ, AccessLevel::USER}, expiry, "", false, true);
   EXPECT_TRUE(tokenResult);
   EXPECT_TRUE(tokenStore.isTokenEphemeral(name));
}


TEST(AuthTokenStoreTest, IsTokenEphemeralReturnsFalseForNonEphemeralTokens)
{
   cleanupDb();

   const std::string name = "test";
   AuthTokenStore tokenStore(getDatabaseConnection);
   boost::posix_time::ptime now =
       boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry =
       now + boost::posix_time::time_duration(1, 0, 0);
   const auto tokenResult = tokenStore.addValidToken(
       name, {Permission::READ, AccessLevel::USER}, expiry);
   EXPECT_TRUE(tokenResult);
   EXPECT_FALSE(tokenStore.isTokenEphemeral(name));
}

} // namespace api
} // namespace auth
} // namespace server
} // namespace rstudio
