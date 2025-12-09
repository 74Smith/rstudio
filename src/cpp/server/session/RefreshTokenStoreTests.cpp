/*
 * RefreshTokenStoreTests.cpp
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

#include <core/Database.hpp>
#include <core/DateTime.hpp>
#include <core/system/encryption/Encryption.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <boost/filesystem.hpp>
#include <gtest/gtest.h>

#include <server/session/RefreshTokenStore.hpp>
#include <server/session/SessionRefreshTokenManager.hpp>
#include <server/auth/api/AuthTokenStore.hpp>

#include "../ServerDatabaseTests.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace rstudio::server::session;

namespace rstudio {
namespace server {
namespace session {
namespace rpc_refresh {
namespace tests {

namespace {
boost::shared_ptr<IConnection> getTestDatabaseConnection()
{
   const char* dbProvider = std::getenv("RSTUDIO_TEST_DATABASE_PROVIDER");
   if (dbProvider != nullptr && std::string(dbProvider) == std::string("postgresql")) {
      auto connectionResult = rstudio::server::test::initializePostgresqlDatabase();
      static boost::shared_ptr<IConnection> connection = connectionResult ? connectionResult.value() : nullptr;
      return connection;
   } else {
      static boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
      static FilePath dbPath = FilePath(boost::filesystem::canonical(tempPath).string())
         .completeChildPath("refresh-token-store-test.sqlite");
      auto connectionResult = rstudio::server::test::initializeSQLiteDatabase(dbPath);
      static boost::shared_ptr<IConnection> connection = connectionResult ? connectionResult.value() : nullptr;
      return connection;
   }
}

void setupDb()
{
   auto connection = getTestDatabaseConnection();
   connection->executeStr("DELETE FROM rpc_cookies");
   connection->executeStr("DELETE FROM session_refresh_tokens");
   connection->executeStr("DELETE FROM user_service_tokens");
   connection->executeStr("DELETE FROM active_session_metadata");
   connection->executeStr("DELETE FROM licensed_users");

   // Add a test user
   Query insertUser = connection->query(
      "INSERT INTO licensed_users (id, user_name, user_id, locked, last_sign_in, is_admin) "
      "VALUES (1, 'test-user', 1000, 0, '', 0)");
   Error error = connection->execute(insertUser);
   if (error)
   {
      ADD_FAILURE() << error.asString();
   }
}

core::Error setupSecureCookie()
{
   core::system::crypto::encryption::initialize();

   // Create a temporary secure cookie key file for testing
   // This follows the pattern used in other test files in the codebase
   static bool initialized = false;
   if (initialized)
      return Success();
   
   static boost::filesystem::path tempPath = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path();
   static FilePath secureKeyPath = FilePath(tempPath.string()).completePath("test-secure-cookie-key");
   
   // Generate a test secure key (must be at least 32 characters for security)
   std::string testSecureKey = core::system::generateUuid(false) + core::system::generateUuid(false);
   
   // Initialize the secure cookie system with the test key
   core::Error error = core::http::secure_cookie::initialize(testSecureKey, secureKeyPath);
   if (error)
      return error;
   
   initialized = true;
   return Success();
}

} // anonymous namespace

TEST(RefreshTokenStoreTests, allocateToken_creates_token_in_memory)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   std::string uuid = "uuid-123";
   std::string sessionId = "test-session-123";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);

   ASSERT_TRUE(tokenResult);
   RefreshToken token = tokenResult.value();
   ASSERT_FALSE(token.plainTextToken.empty());
   ASSERT_EQ(token.username, "test-user");
   ASSERT_EQ(token.expiresAt, expiry);
   ASSERT_EQ(token.tokenStatus, "active");
   ASSERT_EQ(token.refreshTokenKey, AuthTokenStore::hashToken(token.plainTextToken).value());
   ASSERT_EQ(token.jobUuid, uuid);
   ASSERT_EQ(token.sessionId, sessionId);
}

TEST(RefreshTokenStoreTests, allocateToken_handles_optional_sessionId)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Test with no sessionId (job token)
   std::string uuid = "job-uuid-456";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, boost::none, expiry);

   ASSERT_TRUE(tokenResult);
   RefreshToken token = tokenResult.value();
   ASSERT_FALSE(token.plainTextToken.empty());
   ASSERT_EQ(token.username, "test-user");
   ASSERT_EQ(token.jobUuid, uuid);
   ASSERT_FALSE(token.sessionId.has_value());
   ASSERT_EQ(token.tokenStatus, "active");
}

TEST(RefreshTokenStoreTests, associateWithId_stores_token_and_RPC_cookie_in_database)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Allocate a token
   std::string uuid = "uuid-789";
   std::string sessionId = "session-789";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);
   ASSERT_TRUE(tokenResult);
   RefreshToken token = tokenResult.value();
   std::string plainTextToken = token.plainTextToken;

   // Create RPC cookie
   core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie("test-user", uuid);
   rpcCookie.setExpires(boost::posix_time::hours(1));

   // Associate token with ID
   auto result = store.associateWithId(token, rpcCookie);
   ASSERT_TRUE(result);
   RefreshToken storedToken = result.value();

   // Verify token is stored in DB
   auto connection = getTestDatabaseConnection();
   std::string dbTokenKey, dbUsername, dbJobUuid;
   boost::optional<std::string> dbSessionId;
   Query tokenQuery = connection->query(
       "SELECT refresh_token_key, session_id, job_uuid FROM session_refresh_tokens WHERE refresh_token_key = :key")
       .withInput(token.refreshTokenKey, "key")
       .withOutput(dbTokenKey)
       .withOutput(dbSessionId)
       .withOutput(dbJobUuid);
   Error error = connection->execute(tokenQuery);
   ASSERT_FALSE(error);
   ASSERT_EQ(dbTokenKey, token.refreshTokenKey);
   ASSERT_EQ(dbSessionId.value(), sessionId);
   ASSERT_EQ(dbJobUuid, uuid);

   // Verify RPC cookie is stored in DB
   auto cookieHash = AuthTokenStore::hashToken(rpcCookie.value());
   std::string dbCookieHash, dbRefreshTokenKey;
   Query cookieQuery = connection->query(
       "SELECT rpc_cookie_hash, refresh_token_key FROM rpc_cookies WHERE refresh_token_key = :key")
       .withInput(token.refreshTokenKey, "key")
       .withOutput(dbCookieHash)
       .withOutput(dbRefreshTokenKey);
   error = connection->execute(cookieQuery);
   ASSERT_FALSE(error);
   ASSERT_EQ(dbCookieHash, cookieHash.value());
   ASSERT_EQ(dbRefreshTokenKey, token.refreshTokenKey);
   ASSERT_TRUE(storedToken.plainTextToken.empty());
}

TEST(RefreshTokenStoreTests, deleteToken_removes_from_database_and_cache)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Create and store a token
   std::string uuid = "uuid-delete";
   std::string sessionId = "session-delete";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);
   ASSERT_TRUE(tokenResult);
   RefreshToken token = tokenResult.value();
   
   core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
       "test-user", uuid);
   rpcCookie.setExpires(boost::posix_time::hours(1));
   
   auto result = store.associateWithId(token, rpcCookie);
   ASSERT_TRUE(result);
   
   // Verify it's in database
   auto connection = getTestDatabaseConnection();
   std::string dbTokenKey;
   Query verifyQuery = connection->query(
       "SELECT refresh_token_key FROM session_refresh_tokens WHERE refresh_token_key = :key")
       .withInput(token.refreshTokenKey, "key")
       .withOutput(dbTokenKey);
   Error error = connection->execute(verifyQuery);
   ASSERT_FALSE(error);
   ASSERT_EQ(dbTokenKey, token.refreshTokenKey);
   
   // Delete the token
   Error deleteError = store.deleteToken(token.refreshTokenKey);
   ASSERT_FALSE(deleteError);
   
   // Verify it's removed from database
   dbTokenKey.clear();
   error = connection->execute(verifyQuery);
   ASSERT_FALSE(error);
   ASSERT_TRUE(dbTokenKey.empty());
}

TEST(RefreshTokenStoreTests, deleteToken_handles_non_existent_token)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Delete non-existent token should not error
   std::string fakeHashedKey = "fake-hashed-key-12345";
   Error deleteError = store.deleteToken(fakeHashedKey);
   ASSERT_FALSE(deleteError); // Should succeed even if token doesn't exist
}

TEST(RefreshTokenStoreTests, getTokenForSessionId_retrieves_active_token)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Create and store a token for session
   std::string uuid = "uuid-getsession";
   std::string sessionId = "session-getsession";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);
   ASSERT_TRUE(tokenResult);
   RefreshToken token = tokenResult.value();
   
   core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
       "test-user", uuid);
   rpcCookie.setExpires(boost::posix_time::hours(1));
   
   auto result = store.associateWithId(token, rpcCookie);
   ASSERT_TRUE(result);
   
   // Retrieve by session ID
   auto retrievedResult = store.getTokenForSessionId(sessionId);
   ASSERT_TRUE(retrievedResult);
   RefreshToken retrieved = retrievedResult.value();
   
   ASSERT_EQ(retrieved.refreshTokenKey, token.refreshTokenKey);
   ASSERT_EQ(retrieved.sessionId.value(), sessionId);
   ASSERT_EQ(retrieved.jobUuid, uuid);
   ASSERT_EQ(retrieved.userId.value(), result.value().userId.value());
   ASSERT_EQ(retrieved.tokenStatus, "active");
   ASSERT_EQ(retrieved.expiresAt, expiry);
   ASSERT_TRUE(retrieved.createdAt <= boost::posix_time::second_clock::universal_time());
}

TEST(RefreshTokenStoreTests, getTokenForKey_retrieves_token_by_hashed_key)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Create and store token
   std::string uuid = "uuid-getkey";
   std::string sessionId = "session-getkey";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);
   ASSERT_TRUE(tokenResult);
   RefreshToken token = tokenResult.value();
   
   core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
       "test-user", uuid);
   rpcCookie.setExpires(boost::posix_time::hours(1));
   
   auto result = store.associateWithId(token, rpcCookie);
   ASSERT_TRUE(result);
   
   // Retrieve by hashed key
   auto retrievedResult = store.getTokenForKey(token.refreshTokenKey);
   ASSERT_TRUE(retrievedResult);
   RefreshToken retrieved = retrievedResult.value();

   ASSERT_EQ(retrieved.refreshTokenKey, token.refreshTokenKey);
   ASSERT_EQ(retrieved.sessionId.value(), sessionId);
   ASSERT_EQ(retrieved.jobUuid, uuid);
   ASSERT_EQ(retrieved.tokenStatus, "active");
   ASSERT_EQ(retrieved.expiresAt, expiry);
}

TEST(RefreshTokenStoreTests, deleteTokensForJobUuid_removes_all_tokens_for_job)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   std::string targetJobUuid = "target-job-uuid";
   std::string otherJobUuid = "other-job-uuid";
   
   // Create multiple tokens for same job UUID
   std::vector<RefreshToken> targetTokens;
   for (int i = 0; i < 3; ++i) {
      std::string sessionId = "session-" + std::to_string(i);
      boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
      auto tokenResult = store.allocateToken("test-user", targetJobUuid, sessionId, expiry);
      ASSERT_TRUE(tokenResult);
      RefreshToken token = tokenResult.value();
      
      core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
          "test-user", targetJobUuid);
      rpcCookie.setExpires(boost::posix_time::hours(1));
      
      auto result = store.associateWithId(token, rpcCookie);
      if (!result)
         LOG_ERROR_MESSAGE(result.error().asString());
      ASSERT_TRUE(result);
      targetTokens.push_back(result.value());
      sleep(1);
   }
   
   // Create token for different job UUID
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto otherTokenResult = store.allocateToken("test-user", otherJobUuid, std::string("other-session"), expiry);
   ASSERT_TRUE(otherTokenResult);
   RefreshToken otherToken = otherTokenResult.value();
   
   core::http::Cookie otherRpcCookie = sessionRefreshTokenManager().createRpcCookie(
       "test-user", otherJobUuid);
   otherRpcCookie.setExpires(boost::posix_time::hours(24));
   
   auto otherResult = store.associateWithId(otherToken, otherRpcCookie);
   ASSERT_TRUE(otherResult);
   
   // Delete tokens for target job UUID
   Error deleteError = store.deleteTokensForJobUuid(targetJobUuid);
   ASSERT_FALSE(deleteError);
   
   // Verify target tokens are removed from database
   auto connection = getTestDatabaseConnection();
   for (const auto& token : targetTokens) {
      std::string dbTokenKey;
      Query verifyQuery = connection->query(
          "SELECT refresh_token_key FROM session_refresh_tokens WHERE refresh_token_key = :key")
          .withInput(token.refreshTokenKey, "key")
          .withOutput(dbTokenKey);
      Error error = connection->execute(verifyQuery);
      ASSERT_FALSE(error);
      ASSERT_TRUE(dbTokenKey.empty());
   }
   
   // Verify other token remains unaffected
   std::string otherDbTokenKey;
   Query otherVerifyQuery = connection->query(
       "SELECT refresh_token_key FROM session_refresh_tokens WHERE refresh_token_key = :key")
       .withInput(otherToken.refreshTokenKey, "key")
       .withOutput(otherDbTokenKey);
   Error error = connection->execute(otherVerifyQuery);
   ASSERT_FALSE(error);
   ASSERT_EQ(otherDbTokenKey, otherToken.refreshTokenKey);
}

TEST(RefreshTokenStoreTests, deleteTokensForJobUuid_handles_non_existent_job)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Test deleting tokens for job that has no tokens (should succeed)
   Error deleteError = store.deleteTokensForJobUuid("non-existent-job-uuid");
   ASSERT_FALSE(deleteError); // Should succeed even if no tokens exist
}

TEST(RefreshTokenStoreTests, revokeToken_marks_token_as_revoked)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Create token
   std::string uuid = "uuid-revoked";
   std::string sessionId = "session-revoked";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);
   ASSERT_TRUE(tokenResult);
   RefreshToken token = tokenResult.value();
   
   core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
       "test-user", uuid);
   rpcCookie.setExpires(boost::posix_time::hours(1));
   
   auto result = store.associateWithId(token, rpcCookie);
   ASSERT_TRUE(result);
   
   // Revoke the token
   Error revokeError = store.revokeToken(token.refreshTokenKey);
   ASSERT_FALSE(revokeError);
   
   // Verify token_status is updated to 'revoked'
   auto connection = getTestDatabaseConnection();
   std::string tokenStatus;
   boost::optional<std::string> revokedAt, revocationReason;
   Query verifyQuery = connection->query(
       "SELECT token_status, revoked_at, revocation_reason FROM session_refresh_tokens WHERE refresh_token_key = :key")
       .withInput(token.refreshTokenKey, "key")
       .withOutput(tokenStatus)
       .withOutput(revokedAt)
       .withOutput(revocationReason);
   Error error = connection->execute(verifyQuery);
   ASSERT_FALSE(error);
   
   // Verify all revocation fields are set correctly
   ASSERT_EQ(tokenStatus, "revoked");
   ASSERT_TRUE(revokedAt.has_value());
   ASSERT_FALSE(revokedAt.value().empty());
   ASSERT_TRUE(revocationReason.has_value());
   ASSERT_EQ(revocationReason.value(), "rotation");
}

TEST(RefreshTokenStoreTests, revokeToken_handles_non_existent_token)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Test revoking token that doesn't exist (should not error)
   std::string fakeHashedKey = "fake-hashed-key-revoke-12345";
   Error revokeError = store.revokeToken(fakeHashedKey);
   ASSERT_FALSE(revokeError); // Should succeed even if token doesn't exist
}

TEST(RefreshTokenStoreTests, can_create_multiple_tokens_quickly_without_hitting_unique_constraints)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   const int numTokens = 5;
   const boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(1);
   
   // Create multiple tokens/cookies with the same expiry time in a loop
   for (int i = 0; i < numTokens; ++i) {
      std::string sessionId = "session-" + std::to_string(i);
      const std::string jobUuid = "shared-job-uuid" + std::to_string(i);
      
      auto tokenResult = store.allocateToken("test-user", jobUuid, sessionId, expiry);
      ASSERT_TRUE(tokenResult);
      RefreshToken token = tokenResult.value();
      
      core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
          "test-user", jobUuid);
      rpcCookie.setExpires(boost::posix_time::hours(1));
      
      auto result = store.associateWithId(token, rpcCookie);
      ASSERT_TRUE(result);
   }
   
   auto connection = getTestDatabaseConnection();

   int tokenCount = 0;
   Query countQuery = connection->query(
       "SELECT COUNT(*) FROM session_refresh_tokens WHERE user_id = :userId")
       .withInput(1, "userId") // From setupDb()
       .withOutput(tokenCount);
   Error countError = connection->execute(countQuery);
   ASSERT_FALSE(countError);
   ASSERT_EQ(tokenCount, numTokens);
   
   int cookieCount = 0;
   Query cookieCountQuery = connection->query(
       "SELECT COUNT(*) FROM rpc_cookies")
       .withOutput(cookieCount);
   Error cookieCountError = connection->execute(cookieCountQuery);
   ASSERT_FALSE(cookieCountError);
   ASSERT_EQ(cookieCount, numTokens);
}

TEST(RefreshTokenStoreTests, RPC_cookie_is_cascade_deleted_with_token)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Create token and RPC cookie
   std::string uuid = "uuid-rpc";
   std::string sessionId = "session-rpc";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);
   ASSERT_TRUE(tokenResult);
   RefreshToken token = tokenResult.value();
   
   core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
       "test-user", uuid);
   rpcCookie.setExpires(boost::posix_time::hours(2));
   
   auto result = store.associateWithId(token, rpcCookie);
   ASSERT_TRUE(result);
   
   // Verify RPC cookies are stored correctly in rpc_cookies table
   auto connection = getTestDatabaseConnection();
   std::string dbCookieHash, dbRefreshTokenKey, dbStatus;
   int dbUserId;
   boost::optional<std::string> dbExpiresAt;
   
   Query cookieQuery = connection->query(
       "SELECT rpc_cookie_hash, refresh_token_key, user_id, expires_at, status FROM rpc_cookies WHERE refresh_token_key = :key")
       .withInput(token.refreshTokenKey, "key")
       .withOutput(dbCookieHash)
       .withOutput(dbRefreshTokenKey)
       .withOutput(dbUserId)
       .withOutput(dbExpiresAt)
       .withOutput(dbStatus);
   Error error = connection->execute(cookieQuery);
   ASSERT_FALSE(error);
   
   // Test RPC cookie hash generation
   auto expectedHash = AuthTokenStore::hashToken(rpcCookie.value());
   ASSERT_TRUE(expectedHash);
   ASSERT_EQ(dbCookieHash, expectedHash.value());
   
   // Test foreign key relationship between tokens and RPC cookies
   ASSERT_EQ(dbRefreshTokenKey, token.refreshTokenKey);
   ASSERT_EQ(dbUserId, 1); // From setupDb()
   ASSERT_TRUE(dbExpiresAt.has_value());
   ASSERT_EQ(dbStatus, "active");
   
   // Test cascade behavior - when token is deleted, RPC cookie should be cascade deleted
   Error deleteError = store.deleteToken(token.refreshTokenKey);
   ASSERT_FALSE(deleteError);
   
   // Verify token is deleted
   std::string tokenCheck;
   Query tokenQuery = connection->query(
       "SELECT refresh_token_key FROM session_refresh_tokens WHERE refresh_token_key = :key")
       .withInput(token.refreshTokenKey, "key")
       .withOutput(tokenCheck);
   error = connection->execute(tokenQuery);
   ASSERT_FALSE(error);
   ASSERT_TRUE(tokenCheck.empty());
   
   // RPC cookie should also be cascade deleted
   std::string cookieCheck;
   Query cookieCheckQuery = connection->query(
       "SELECT rpc_cookie_hash FROM rpc_cookies WHERE refresh_token_key = :key")
       .withInput(token.refreshTokenKey, "key")
       .withOutput(cookieCheck);
   error = connection->execute(cookieCheckQuery);
   ASSERT_FALSE(error);
   ASSERT_TRUE(cookieCheck.empty());
}

TEST(RefreshTokenStoreTests, loadRpcCookieCacheFromDatabase_cleans_up_invalid_data_and_loads_valid_cookies)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);
   auto connection = getTestDatabaseConnection();

   // Create an active session for valid token testing
   Query insertSession = connection->query(
      "INSERT INTO active_session_metadata (session_id, user_id, workbench, created, last_used, activity_state, label, launch_parameters, project) "
      "VALUES ('valid-session', 1, 'r', '2025-11-21T10:00:00Z', '2025-11-21T10:00:00Z', 'running', 'Test Session', '{}', 'test-project')");
   Error sessionError = connection->execute(insertSession);
   ASSERT_FALSE(sessionError);

   boost::posix_time::ptime now = boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime futureTime = now + boost::posix_time::hours(1);
   boost::posix_time::ptime pastTime = now - boost::posix_time::hours(1);

   // Helper function to create and store tokens
   auto createToken = [&](const std::string& sessionId, const boost::posix_time::ptime& expiry) -> std::pair<RefreshToken, std::string> {
      auto tokenResult = store.allocateToken("test-user", "test-project" + sessionId, "test-project" + sessionId, expiry);
      if (!tokenResult) {
         ADD_FAILURE() << "Failed to allocate token";
         return {{}, ""};
      }

      core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie("test-user", "test-project" + sessionId);
      rpcCookie.setExpires(boost::posix_time::hours(1));

      auto result = store.associateWithId(tokenResult.value(), rpcCookie);
      if (!result) {
         ADD_FAILURE() << "Failed to associate with ID";
         return {{}, ""};
      }

      auto cookieHash = AuthTokenStore::hashToken(rpcCookie.value());
      if (!cookieHash) {
         ADD_FAILURE() << "Failed to hash cookie";
         return {{}, ""};
      }

      return {result.value(), cookieHash.value()};
   };

   // Create valid token with matching session
   auto [validToken, validCookieHash] = createToken("valid-session", futureTime);

   // Create expired token 
   auto [expiredToken, expiredCookieHash] = createToken("expired-session", pastTime);

   // Create token with invalid session (no matching active_session_metadata)
   auto [invalidSessionToken, invalidSessionCookieHash] = createToken("nonexistent-session", futureTime);

   // Create revoked token
   auto [revokedToken, revokedCookieHash] = createToken("revoked-session", futureTime);
   Error revokeError = store.revokeToken(revokedToken.refreshTokenKey);
   ASSERT_FALSE(revokeError);

   // Manually create an additional expired RPC cookie linked to valid token
   std::string expiredRpcOnlyCookieValue = "expired-rpc-only-cookie";
   auto expiredRpcOnlyHash = AuthTokenStore::hashToken(expiredRpcOnlyCookieValue);
   ASSERT_TRUE(expiredRpcOnlyHash);
   std::string expiredTimeStr = date_time::format(pastTime, date_time::kIso8601Format);
   Query insertExpiredRpc = connection->query(
      "INSERT INTO rpc_cookies (rpc_cookie_hash, refresh_token_key, user_id, expires_at, status) "
      "VALUES (:hash, :key, 1, :expires, 'active')")
      .withInput(expiredRpcOnlyHash.value(), "hash")
      .withInput(validToken.refreshTokenKey, "key")
      .withInput(expiredTimeStr, "expires");
   ASSERT_FALSE(connection->execute(insertExpiredRpc));

   // Manually create a revoked RPC cookie linked to valid token
   std::string revokedRpcOnlyCookieValue = "revoked-rpc-only-cookie";
   auto revokedRpcOnlyHash = AuthTokenStore::hashToken(revokedRpcOnlyCookieValue);
   ASSERT_TRUE(revokedRpcOnlyHash);
   std::string futureTimeStr = date_time::format(futureTime, date_time::kIso8601Format);
   Query insertRevokedRpc = connection->query(
      "INSERT INTO rpc_cookies (rpc_cookie_hash, refresh_token_key, user_id, expires_at, status) "
      "VALUES (:hash, :key, 1, :expires, 'revoked')")
      .withInput(revokedRpcOnlyHash.value(), "hash")
      .withInput(validToken.refreshTokenKey, "key")
      .withInput(futureTimeStr, "expires");
   ASSERT_FALSE(connection->execute(insertRevokedRpc));

   // Verify all test data was inserted (4 tokens, 6 RPC cookies)
   int initialTokenCount = 0, initialCookieCount = 0;
   Query countTokens = connection->query("SELECT COUNT(*) FROM session_refresh_tokens").withOutput(initialTokenCount);
   Query countCookies = connection->query("SELECT COUNT(*) FROM rpc_cookies").withOutput(initialCookieCount);
   ASSERT_FALSE(connection->execute(countTokens));
   ASSERT_FALSE(connection->execute(countCookies));
   ASSERT_EQ(initialTokenCount, 4); // valid, expired, invalid-session, revoked
   ASSERT_EQ(initialCookieCount, 6); // 4 from tokens + 2 manually added

   // Test the cache loading function
   Error loadError = store.cleanupInvalidTokensAndCookies();
   ASSERT_FALSE(loadError);

   // Verify cleanup: only valid token should remain
   int finalTokenCount = 0, finalCookieCount = 0;
   Query countTokensFinal = connection->query("SELECT COUNT(*) FROM session_refresh_tokens").withOutput(finalTokenCount);
   Query countCookiesFinal = connection->query("SELECT COUNT(*) FROM rpc_cookies").withOutput(finalCookieCount);
   ASSERT_FALSE(connection->execute(countTokensFinal));
   ASSERT_FALSE(connection->execute(countCookiesFinal));
   ASSERT_EQ(finalTokenCount, 1);    // Only valid token remains
   ASSERT_EQ(finalCookieCount, 1);   // Only valid RPC cookie remains

   // Verify the remaining token and cookie are the valid ones
   std::string remainingTokenKey, remainingCookieHash;
   Query getRemaining = connection->query("SELECT refresh_token_key FROM session_refresh_tokens").withOutput(remainingTokenKey);
   Query getRemainingCookie = connection->query("SELECT rpc_cookie_hash FROM rpc_cookies").withOutput(remainingCookieHash);
   ASSERT_FALSE(connection->execute(getRemaining));
   ASSERT_FALSE(connection->execute(getRemainingCookie));
   ASSERT_EQ(remainingTokenKey, validToken.refreshTokenKey);
   ASSERT_EQ(remainingCookieHash, validCookieHash);
}

TEST(RefreshTokenStoreTests, Cache_Stats)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // manually insert token and rpc cookie into database, bypassing cache
   auto connection = getTestDatabaseConnection();
   std::string validHash = "test-cookie-hash-12345";
   std::string tokenKey = "test-token-key-12345";
   std::string formattedExpiry = date_time::format(
       boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(1), 
       date_time::kIso8601Format);
   
   Query tokenInsert = connection->query(
       "INSERT INTO session_refresh_tokens (refresh_token_key, user_id, job_uuid, created_at, expires_at, token_status) "
       "VALUES (:key, 1, 'test-job', :created, :expires, 'active')")
       .withInput(tokenKey, "key")
       .withInput(formattedExpiry, "created")
       .withInput(formattedExpiry, "expires");
   ASSERT_FALSE(connection->execute(tokenInsert));

   Query cookieInsert = connection->query(
       "INSERT INTO rpc_cookies (rpc_cookie_hash, refresh_token_key, user_id, expires_at, status) "
       "VALUES (:hash, :token_key, 1, :expires_at, 'active')")
       .withInput(validHash, "hash")
       .withInput(tokenKey, "token_key")
       .withInput(formattedExpiry, "expires_at");
   ASSERT_FALSE(connection->execute(cookieInsert));

   // Cache miss
   ASSERT_EQ(store.isCookieHashInStore(validHash).value(), true);
   
   // Cache hit  
   ASSERT_EQ(store.isCookieHashInStore(validHash).value(), true);
   
   // Unknown hash
   ASSERT_EQ(store.isCookieHashInStore("unknown-hash").value(), false);

   // Check final stats
   auto stats = store.getCacheStatsSnapshot(false);
   ASSERT_EQ(stats.cacheHits, 1);
   ASSERT_EQ(stats.cacheMisses, 2);
   ASSERT_EQ(stats.unknownLookup, 1);
   ASSERT_EQ(stats.cacheSize, 1);
}


} // namespace tests
} // namespace rpc_refresh
} // namespace session
} // namespace server
} // namespace rstudio
