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

#include <tests/TestThat.hpp>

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
   static boost::shared_ptr<IConnection> connection =
       initializeSQLiteDatabase(dbPath);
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
   expect_true(token.key == key);
   expect_true(token.name == name);
   expect_true(token.identity == key.substr(0, 4));
   expect_true(token.scope.permission == scope.permission);
   expect_true(token.scope.accessLevel == scope.accessLevel);
   expect_true(token.isHashed == isHashed);
   expect_true(token.isEphemeral == isEphemeral);
   expect_true(token.expiry == expiry);
   // check that created and lastUsed are within 1 second of now
   expect_true(token.created >= now &&
               token.created <= now + time_duration(0, 0, 1));
   expect_true(token.lastUsed >= now &&
               token.lastUsed <= now + time_duration(0, 0, 1));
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
   expect_true(rowIt != rows.end());
   expect_true(rowIt->get<std::string>(TokenColumn::KEY) == validToken.key);
   expect_true(static_cast<Permission>(rowIt->get<int>(
                   TokenColumn::PERMISSION)) == validToken.scope.permission);
   expect_true(static_cast<AccessLevel>(rowIt->get<int>(
                   TokenColumn::ACCESS_LEVEL)) == validToken.scope.accessLevel);
   expect_true(rowIt->get<std::string>(TokenColumn::NAME) == validToken.name);
   ptime created;
   date_time::parseUtcTimeFromIso8601String(
       rowIt->get<std::string>(TokenColumn::CREATED), &created);
   expect_true(created == validToken.created);
   ptime lastUsed;
   date_time::parseUtcTimeFromIso8601String(
       rowIt->get<std::string>(TokenColumn::LAST_USED), &lastUsed);
   expect_true(lastUsed == validToken.lastUsed);
   ptime expiryTime;
   date_time::parseUtcTimeFromIso8601String(
       rowIt->get<std::string>(TokenColumn::EXPIRES), &expiryTime);
   expect_true(expiryTime == validToken.expiry);
}

void expectTokenExistsInDb(const Token& token)
{
   auto connection = getDatabaseConnection();
   Query query = connection->query(kSelectFromKeyQuery).withInput(token.key);
   Rowset rows;
   auto result = connection->execute(query, rows);
   expect_false(result);
   validateDatabaseToken(token, rows);
}

void expectTokenDoesNotExistInDb(const std::string& key)
{
   auto connection = getDatabaseConnection();
   Query query = connection->query(kSelectFromKeyQuery).withInput(key);
   Rowset rows;
   auto result = connection->execute(query, rows);
   expect_false(result);
   const auto row = getRowFromKey(rows, key);
   expect_true(row == rows.end());
}

} // anonymous namespace

test_context("User Service Token Store Tests")
{
   test_that("Generate token creates a 32 character token")
   {
      auto result = AuthTokenStore::generateToken();
      expect_true(result);
      expect_true(result.value().size() == 32);
   }

   test_that("Can add token with READ scope")
   {
      cleanupDb();

      AuthTokenStore tokenStore(getDatabaseConnection);
      auto now = second_clock::universal_time();
      auto expiry = now + time_duration(1, 0, 0);
      const std::string key = "test";
      const std::string hashedKey = AuthTokenStore::hashToken(key).value();
      const auto addTokenResult = tokenStore.addValidToken(
          key, {Permission::READ, AccessLevel::USER}, expiry, key);
      expect_true(addTokenResult);
      expect_true(addTokenResult.value() == key);
      const auto tokens = tokenStore.getTokens();
      expect_true(tokens.size() == 1);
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

   test_that("Can add token with WRITE scope")
   {
      cleanupDb();

      AuthTokenStore tokenStore(getDatabaseConnection);
      auto now = second_clock::universal_time();
      auto expiry = now + time_duration(1, 0, 0);
      const std::string key = "test";
      const std::string hashedKey = AuthTokenStore::hashToken(key).value();
      const auto addTokenResult = tokenStore.addValidToken(
          key, {Permission::WRITE, AccessLevel::USER}, expiry, key);
      expect_true(addTokenResult);
      expect_true(addTokenResult.value() == key);
      const auto tokens = tokenStore.getTokens();
      expect_true(tokens.size() == 1);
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

   test_that("Can add ephemeral token")
   {
      cleanupDb();

      AuthTokenStore tokenStore(getDatabaseConnection);
      auto now = second_clock::universal_time();
      auto expiry = now + time_duration(1, 0, 0);
      const std::string key = "test";
      const std::string hashedKey = AuthTokenStore::hashToken(key).value();
      const auto result = tokenStore.addValidToken(
          key, {Permission::READ, AccessLevel::USER}, expiry, key, true, true);
      expect_true(result);
      const auto tokens = tokenStore.getTokens();
      expect_true(tokens.size() == 1);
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

   test_that("Unable to add non-hashed, non-ephemeral, write token")
   {
      cleanupDb();

      AuthTokenStore tokenStore(getDatabaseConnection);
      auto now = second_clock::universal_time();
      auto expiry = now + time_duration(1, 0, 0);
      expect_false(
          tokenStore.addValidToken("test",
                                   {Permission::WRITE, AccessLevel::USER},
                                   expiry,
                                   "test",
                                   false,
                                   false));
   }

   test_that("Can add non-hashed, non-ephemeral, read token")
   {
      AuthTokenStore tokenStore(getDatabaseConnection);
      auto now = second_clock::universal_time();
      auto expiry = now + time_duration(1, 0, 0);
      expect_true(
          tokenStore.addValidToken("test",
                                   {Permission::READ, AccessLevel::USER},
                                   expiry,
                                   "test",
                                   false,
                                   false));
   }

   test_that("Token store generates a token key if none is provided")
   {
      cleanupDb();

      AuthTokenStore tokenStore(getDatabaseConnection);
      auto now = second_clock::universal_time();
      auto expiry = now + time_duration(1, 0, 0);
      const std::string key = "test";
      const auto addTokenResult = tokenStore.addValidToken(
          key, {Permission::WRITE, AccessLevel::USER}, expiry);
      expect_true(addTokenResult);
      const auto tokenValue = addTokenResult.value();
      const auto hashedTokenValue =
          AuthTokenStore::hashToken(tokenValue).value();
      expect_true(addTokenResult.value().size() == 32);
      const auto tokens = tokenStore.getTokens();
      expect_true(tokens.size() == 1);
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

   test_that("Unable to add two tokens with the same key")
   {
      cleanupDb();

      AuthTokenStore tokenStore(getDatabaseConnection);
      auto now = second_clock::universal_time();
      auto expiry = now + time_duration(1, 0, 0);
      const std::string key = "test";
      auto addTokenResult = tokenStore.addValidToken(
          key, {Permission::READ, AccessLevel::USER}, expiry, key, false);
      expect_true(addTokenResult);

      addTokenResult = tokenStore.addValidToken(
          key, {Permission::READ, AccessLevel::USER}, expiry, key, false);
      expect_false(addTokenResult);
      // The original key should be returned in the error
      expect_true(addTokenResult.error().getProperty("token") == key);

      const auto tokens = tokenStore.getTokens();
      expect_true(tokens.size() == 1);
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

   test_that("Can add non-hashed token")
   {
      cleanupDb();

      AuthTokenStore tokenStore(getDatabaseConnection);
      auto now = second_clock::universal_time();
      auto expiry = now + time_duration(1, 0, 0);
      const std::string key = "test";
      tokenStore.addValidToken(
          key, {Permission::READ, AccessLevel::USER}, expiry, key, false, true);
      const auto tokens = tokenStore.getTokens();
      expect_true(tokens.size() == 1);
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

   // This test mimics the behavior of a load balanced environment where two
   // nodes try to add the same token
   test_that("A token that exists in the database but not the token store is "
             "added when addValidToken is called")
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
         expect_true(addTokenResult);
         expectTokenExistsInDb(tokenStore.getTokens().at(key));
      }

      auto tokens = tokenStore.getTokens();
      expect_true(tokens.size() == 0);
      const auto addTokenResult = tokenStore.addValidToken(
          key, {Permission::READ, AccessLevel::USER}, expiry, key, false);
      expect_false(addTokenResult);
      expect_true(addTokenResult.error().getProperty("token") == key);

      tokens = tokenStore.getTokens();
      expect_true(tokens.size() == 1);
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

   test_that("Token with no expiry")
   {
      cleanupDb();

      AuthTokenStore tokenStore(getDatabaseConnection);
      auto now = second_clock::universal_time();
      const std::string key = "test";
      const std::string hashedKey = AuthTokenStore::hashToken(key).value();
      const auto addTokenResult = tokenStore.addValidToken(
          key, {Permission::READ, AccessLevel::USER}, not_a_date_time, key);
      expect_true(addTokenResult);
      const auto tokens = tokenStore.getTokens();
      expect_true(tokens.size() == 1);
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

   test_that("Revoke token")
   {
      cleanupDb();

      AuthTokenStore tokenStore(getDatabaseConnection);
      auto now = second_clock::universal_time();
      auto expiry = now + time_duration(1, 0, 0);
      const std::string key = "test";
      const std::string hashedKey = AuthTokenStore::hashToken(key).value();
      const auto addTokenResult = tokenStore.addValidToken(
          key, {Permission::READ, AccessLevel::USER}, expiry, key);
      expect_true(addTokenResult);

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
      expect_true(tokens.size() == 0);

      expectTokenDoesNotExistInDb(hashedKey);
   }

   test_that("Multiple tokens can be added")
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
      expect_true(addTokenResult);
      addTokenResult = tokenStore.addValidToken(
          key2, {Permission::WRITE, AccessLevel::USER}, expiry, key2);
      expect_true(addTokenResult);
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

   test_that("GET request with READ scoped token is valid")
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
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      createRequest(request, token, "GET");

      expect_true(tokenStore.validateRequest(request));
   }

   test_that("GET request with WRITE scoped token is valid")
   {
      cleanupDb();

      AuthTokenStore tokenStore(getDatabaseConnection);
      boost::posix_time::ptime now =
          boost::posix_time::second_clock::universal_time();
      boost::posix_time::ptime expiry =
          now + boost::posix_time::time_duration(1, 0, 0);
      const auto tokenResult = tokenStore.addValidToken(
          "test", {Permission::WRITE, AccessLevel::USER}, expiry);
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      createRequest(request, token, "GET");

      expect_true(tokenStore.validateRequest(request));
   }

   test_that("POST request with WRITE scoped token is valid")
   {
      cleanupDb();

      AuthTokenStore tokenStore(getDatabaseConnection);
      boost::posix_time::ptime now =
          boost::posix_time::second_clock::universal_time();
      boost::posix_time::ptime expiry =
          now + boost::posix_time::time_duration(1, 0, 0);
      const auto tokenResult = tokenStore.addValidToken(
          "test", {Permission::WRITE, AccessLevel::USER}, expiry);
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      createRequest(request, token, "POST");

      expect_true(tokenStore.validateRequest(request));
   }

   test_that("POST request with READ scoped token is invalid")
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
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      createRequest(request, token, "POST");

      expect_false(tokenStore.validateRequest(request));
   }

   test_that("DELETE request with WRITE scoped token is valid")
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
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      createRequest(request, token, "DELETE");

      expect_true(tokenStore.validateRequest(request));
   }

   test_that("")

       test_that("DELETE request with READ scoped token is invalid")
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
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      createRequest(request, token, "DELETE");

      expect_false(tokenStore.validateRequest(request));
   }

   test_that("PUT request with WRITE scoped token is valid")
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
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      createRequest(request, token, "PUT");

      expect_true(tokenStore.validateRequest(request));
   }

   test_that("PUT request with READ scoped token is invalid")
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
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      createRequest(request, token, "PUT");

      expect_false(tokenStore.validateRequest(request));
   }

   test_that("PATCH request with WRITE scoped token is valid")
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
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      createRequest(request, token, "PATCH");

      expect_true(tokenStore.validateRequest(request));
   }

   test_that("PATCH request with READ scoped token is invalid")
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
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      createRequest(request, token, "PATCH");

      expect_false(tokenStore.validateRequest(request));
   }

   test_that("Request with token that is in database but not token store is "
             "valid (token is added to token store after request is validated)")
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
         expect_true(tokenResult);
         token = tokenResult.value();
      }

      auto tokens = tokenStore.getTokens();
      expect_true(tokens.size() == 0);

      http::Request request;
      createRequest(request, token, "GET");

      expect_true(tokenStore.validateRequest(request));
      tokens = tokenStore.getTokens();
      expect_true(tokens.size() == 1);
   }

   test_that("Request with expired token is invalid")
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
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      createRequest(request, token, "GET");

      expect_false(tokenStore.validateRequest(request));
   }

   test_that("Request with no Authorization header is invalid")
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
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      request.setMethod("GET");

      expect_false(tokenStore.validateRequest(request));
   }

   test_that("Request with revoked token is invalid")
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
      expect_true(tokenResult);
      const auto token = tokenResult.value();
      tokenStore.revokeToken(name);

      http::Request request;
      createRequest(request, token, "GET");

      expect_false(tokenStore.validateRequest(request));
   }

   test_that("Request for shadow password with user access level is invalid")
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
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      createRequest(request, token, "GET");
      request.setUri("http://localhost:8787/scim/"
                     "v2?attributes=urn:rstudio:params:scim:schemas:extension:"
                     "workbench:1.0:User:shadowPassword");

      expect_false(tokenStore.validateRequest(request));
   }

   test_that("Request for shadow password with admin access level is valid")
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
      expect_true(tokenResult);
      const auto token = tokenResult.value();

      http::Request request;
      createRequest(request, token, "GET");
      request.setUri("http://localhost:8787/scim/"
                     "v2?attributes=urn:rstudio:params:scim:schemas:extension:"
                     "workbench:1.0:User:shadowPassword");

      expect_true(tokenStore.validateRequest(request));
   }

   test_that("Tokens are loaded from the database")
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
         expect_true(tokenResult);
         const auto tokenKey = tokenResult.value();
         hashedKey = AuthTokenStore::hashToken(tokenKey).value();
         const auto tokens = tokenStore.getTokens();
         expect_true(tokens.size() == 1);
         const auto& token = tokens.at(hashedKey);
         expectTokenExistsInDb(token);
      }
      {
         AuthTokenStore tokenStore(getDatabaseConnection);
         const auto tokens = tokenStore.getTokens();
         expect_true(tokens.size() == 1);
         expect_true(tokens.at(hashedKey).key == hashedKey);
      }
   }

   test_that("isTokenEphemeral returns true for ephemeral tokens")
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
      expect_true(tokenResult);
      expect_true(tokenStore.isTokenEphemeral(name));
   }

   test_that("isTokenEphemeral returns false for non-ephemeral tokens")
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
      expect_true(tokenResult);
      expect_false(tokenStore.isTokenEphemeral(name));
   }
}

} // namespace api
} // namespace auth
} // namespace server
} // namespace rstudio
