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
#include <tests/vendor/catch.hpp>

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
      static boost::shared_ptr<IConnection> connection = rstudio::server::test::initializePostgresqlDatabase();
      return connection;
   } else {
      static boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
      static FilePath dbPath = FilePath(boost::filesystem::canonical(tempPath).string())
         .completeChildPath("refresh-token-store-test.sqlite");
      static boost::shared_ptr<IConnection> connection = rstudio::server::test::initializeSQLiteDatabase(dbPath);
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
      FAIL(error.asString());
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

TEST_CASE("RefreshTokenStore - allocateToken creates token in memory")
{
   setupDb();
   REQUIRE_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   std::string uuid = "uuid-123";
   std::string sessionId = "test-session-123";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);

   REQUIRE(tokenResult);
   RefreshToken token = tokenResult.value();
   REQUIRE_FALSE(token.plainTextToken.empty());
   REQUIRE(token.username == "test-user");
   REQUIRE(token.expiresAt == expiry);
   REQUIRE(token.tokenStatus == "active");
   REQUIRE(token.refreshTokenKey == AuthTokenStore::hashToken(token.plainTextToken).value());
   REQUIRE(token.jobUuid == uuid);
   REQUIRE(token.sessionId == sessionId);
}

TEST_CASE("RefreshTokenStore - allocateToken handles optional sessionId")
{
   setupDb();
   REQUIRE_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Test with no sessionId (job token)
   std::string uuid = "job-uuid-456";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, boost::none, expiry);

   REQUIRE(tokenResult);
   RefreshToken token = tokenResult.value();
   REQUIRE_FALSE(token.plainTextToken.empty());
   REQUIRE(token.username == "test-user");
   REQUIRE(token.jobUuid == uuid);
   REQUIRE_FALSE(token.sessionId.has_value());
   REQUIRE(token.tokenStatus == "active");
}

TEST_CASE("RefreshTokenStore - associateWithId stores token and RPC cookie in database")
{
   setupDb();
   REQUIRE_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Allocate a token
   std::string uuid = "uuid-789";
   std::string sessionId = "session-789";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);
   REQUIRE(tokenResult);
   RefreshToken token = tokenResult.value();
   std::string plainTextToken = token.plainTextToken;

   // Create RPC cookie
   core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie("test-user", uuid);
   rpcCookie.setExpires(boost::posix_time::hours(1));

   // Associate token with ID
   auto result = store.associateWithId(token, rpcCookie);
   REQUIRE(result);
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
   REQUIRE_FALSE(error);
   REQUIRE(dbTokenKey == token.refreshTokenKey);
   REQUIRE(dbSessionId.value() == sessionId);
   REQUIRE(dbJobUuid == uuid);

   // Verify RPC cookie is stored in DB
   auto cookieHash = AuthTokenStore::hashToken(rpcCookie.value());
   std::string dbCookieHash, dbRefreshTokenKey;
   Query cookieQuery = connection->query(
       "SELECT rpc_cookie_hash, refresh_token_key FROM rpc_cookies WHERE refresh_token_key = :key")
       .withInput(token.refreshTokenKey, "key")
       .withOutput(dbCookieHash)
       .withOutput(dbRefreshTokenKey);
   error = connection->execute(cookieQuery);
   REQUIRE_FALSE(error);
   REQUIRE(dbCookieHash == cookieHash.value());
   REQUIRE(dbRefreshTokenKey == token.refreshTokenKey);
   REQUIRE(storedToken.plainTextToken.empty());
}

TEST_CASE("RefreshTokenStore - deleteToken removes from database and cache")
{
   setupDb();
   REQUIRE_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Create and store a token
   std::string uuid = "uuid-delete";
   std::string sessionId = "session-delete";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);
   REQUIRE(tokenResult);
   RefreshToken token = tokenResult.value();
   
   core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
       "test-user", uuid);
   rpcCookie.setExpires(boost::posix_time::hours(1));
   
   auto result = store.associateWithId(token, rpcCookie);
   REQUIRE(result);
   
   // Verify it's in database
   auto connection = getTestDatabaseConnection();
   std::string dbTokenKey;
   Query verifyQuery = connection->query(
       "SELECT refresh_token_key FROM session_refresh_tokens WHERE refresh_token_key = :key")
       .withInput(token.refreshTokenKey, "key")
       .withOutput(dbTokenKey);
   Error error = connection->execute(verifyQuery);
   REQUIRE_FALSE(error);
   REQUIRE(dbTokenKey == token.refreshTokenKey);
   
   // Delete the token
   Error deleteError = store.deleteToken(token.refreshTokenKey);
   REQUIRE_FALSE(deleteError);
   
   // Verify it's removed from database
   dbTokenKey.clear();
   error = connection->execute(verifyQuery);
   REQUIRE_FALSE(error);
   REQUIRE(dbTokenKey.empty());
}

TEST_CASE("RefreshTokenStore - deleteToken handles non-existent token")
{
   setupDb();
   REQUIRE_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Delete non-existent token should not error
   std::string fakeHashedKey = "fake-hashed-key-12345";
   Error deleteError = store.deleteToken(fakeHashedKey);
   REQUIRE_FALSE(deleteError); // Should succeed even if token doesn't exist
}

TEST_CASE("RefreshTokenStore - getTokenForSessionId retrieves active token")
{
   setupDb();
   REQUIRE_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Create and store a token for session
   std::string uuid = "uuid-getsession";
   std::string sessionId = "session-getsession";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);
   REQUIRE(tokenResult);
   RefreshToken token = tokenResult.value();
   
   core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
       "test-user", uuid);
   rpcCookie.setExpires(boost::posix_time::hours(1));
   
   auto result = store.associateWithId(token, rpcCookie);
   REQUIRE(result);
   
   // Retrieve by session ID
   auto retrievedResult = store.getTokenForSessionId(sessionId);
   REQUIRE(retrievedResult);
   RefreshToken retrieved = retrievedResult.value();
   
   REQUIRE(retrieved.refreshTokenKey == token.refreshTokenKey);
   REQUIRE(retrieved.sessionId.value() == sessionId);
   REQUIRE(retrieved.jobUuid == uuid);
   REQUIRE(retrieved.userId.value() == result.value().userId.value());
   REQUIRE(retrieved.tokenStatus == "active");
   REQUIRE(retrieved.expiresAt == expiry);
   REQUIRE(retrieved.createdAt <= boost::posix_time::second_clock::universal_time());
}

TEST_CASE("RefreshTokenStore - getTokenForKey retrieves token by hashed key")
{
   setupDb();
   REQUIRE_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Create and store token
   std::string uuid = "uuid-getkey";
   std::string sessionId = "session-getkey";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);
   REQUIRE(tokenResult);
   RefreshToken token = tokenResult.value();
   
   core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
       "test-user", uuid);
   rpcCookie.setExpires(boost::posix_time::hours(1));
   
   auto result = store.associateWithId(token, rpcCookie);
   REQUIRE(result);
   
   // Retrieve by hashed key
   auto retrievedResult = store.getTokenForKey(token.refreshTokenKey);
   REQUIRE(retrievedResult);
   RefreshToken retrieved = retrievedResult.value();

   REQUIRE(retrieved.refreshTokenKey == token.refreshTokenKey);
   REQUIRE(retrieved.sessionId.value() == sessionId);
   REQUIRE(retrieved.jobUuid == uuid);
   REQUIRE(retrieved.tokenStatus == "active");
   REQUIRE(retrieved.expiresAt == expiry);
}

TEST_CASE("RefreshTokenStore - deleteTokensForJobUuid removes all tokens for job")
{
   setupDb();
   REQUIRE_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   std::string targetJobUuid = "target-job-uuid";
   std::string otherJobUuid = "other-job-uuid";
   
   // Create multiple tokens for same job UUID
   std::vector<RefreshToken> targetTokens;
   for (int i = 0; i < 3; ++i) {
      std::string sessionId = "session-" + std::to_string(i);
      boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
      auto tokenResult = store.allocateToken("test-user", targetJobUuid, sessionId, expiry);
      REQUIRE(tokenResult);
      RefreshToken token = tokenResult.value();
      
      core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
          "test-user", targetJobUuid);
      rpcCookie.setExpires(boost::posix_time::hours(1));
      
      auto result = store.associateWithId(token, rpcCookie);
      if (!result)
         LOG_ERROR_MESSAGE(result.error().asString());
      REQUIRE(result);
      targetTokens.push_back(result.value());
      sleep(1);
   }
   
   // Create token for different job UUID
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto otherTokenResult = store.allocateToken("test-user", otherJobUuid, std::string("other-session"), expiry);
   REQUIRE(otherTokenResult);
   RefreshToken otherToken = otherTokenResult.value();
   
   core::http::Cookie otherRpcCookie = sessionRefreshTokenManager().createRpcCookie(
       "test-user", otherJobUuid);
   otherRpcCookie.setExpires(boost::posix_time::hours(24));
   
   auto otherResult = store.associateWithId(otherToken, otherRpcCookie);
   REQUIRE(otherResult);
   
   // Delete tokens for target job UUID
   Error deleteError = store.deleteTokensForJobUuid(targetJobUuid);
   REQUIRE_FALSE(deleteError);
   
   // Verify target tokens are removed from database
   auto connection = getTestDatabaseConnection();
   for (const auto& token : targetTokens) {
      std::string dbTokenKey;
      Query verifyQuery = connection->query(
          "SELECT refresh_token_key FROM session_refresh_tokens WHERE refresh_token_key = :key")
          .withInput(token.refreshTokenKey, "key")
          .withOutput(dbTokenKey);
      Error error = connection->execute(verifyQuery);
      REQUIRE_FALSE(error);
      REQUIRE(dbTokenKey.empty());
   }
   
   // Verify other token remains unaffected
   std::string otherDbTokenKey;
   Query otherVerifyQuery = connection->query(
       "SELECT refresh_token_key FROM session_refresh_tokens WHERE refresh_token_key = :key")
       .withInput(otherToken.refreshTokenKey, "key")
       .withOutput(otherDbTokenKey);
   Error error = connection->execute(otherVerifyQuery);
   REQUIRE_FALSE(error);
   REQUIRE(otherDbTokenKey == otherToken.refreshTokenKey);
}

TEST_CASE("RefreshTokenStore - deleteTokensForJobUuid handles non-existent job")
{
   setupDb();
   REQUIRE_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Test deleting tokens for job that has no tokens (should succeed)
   Error deleteError = store.deleteTokensForJobUuid("non-existent-job-uuid");
   REQUIRE_FALSE(deleteError); // Should succeed even if no tokens exist
}

TEST_CASE("RefreshTokenStore - revokeToken marks token as revoked")
{
   setupDb();
   REQUIRE_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Create token
   std::string uuid = "uuid-revoked";
   std::string sessionId = "session-revoked";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);
   REQUIRE(tokenResult);
   RefreshToken token = tokenResult.value();
   
   core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
       "test-user", uuid);
   rpcCookie.setExpires(boost::posix_time::hours(1));
   
   auto result = store.associateWithId(token, rpcCookie);
   REQUIRE(result);
   
   // Revoke the token
   Error revokeError = store.revokeToken(token.refreshTokenKey);
   REQUIRE_FALSE(revokeError);
   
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
   REQUIRE_FALSE(error);
   
   // Verify all revocation fields are set correctly
   REQUIRE(tokenStatus == "revoked");
   REQUIRE(revokedAt.has_value());
   REQUIRE_FALSE(revokedAt.value().empty());
   REQUIRE(revocationReason.has_value());
   REQUIRE(revocationReason.value() == "rotation");
}

TEST_CASE("RefreshTokenStore - revokeToken handles non-existent token")
{
   setupDb();
   REQUIRE_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Test revoking token that doesn't exist (should not error)
   std::string fakeHashedKey = "fake-hashed-key-revoke-12345";
   Error revokeError = store.revokeToken(fakeHashedKey);
   REQUIRE_FALSE(revokeError); // Should succeed even if token doesn't exist
}

TEST_CASE("RefreshTokenStore - can create multiple tokens quickly without hitting unique constraints")
{
   setupDb();
   REQUIRE_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   const int numTokens = 5;
   const boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(1);
   
   // Create multiple tokens/cookies with the same expiry time in a loop
   for (int i = 0; i < numTokens; ++i) {
      std::string sessionId = "session-" + std::to_string(i);
      const std::string jobUuid = "shared-job-uuid" + std::to_string(i);
      
      auto tokenResult = store.allocateToken("test-user", jobUuid, sessionId, expiry);
      REQUIRE(tokenResult);
      RefreshToken token = tokenResult.value();
      
      core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
          "test-user", jobUuid);
      rpcCookie.setExpires(boost::posix_time::hours(1));
      
      auto result = store.associateWithId(token, rpcCookie);
      REQUIRE(result);
   }
   
   auto connection = getTestDatabaseConnection();

   int tokenCount = 0;
   Query countQuery = connection->query(
       "SELECT COUNT(*) FROM session_refresh_tokens WHERE user_id = :userId")
       .withInput(1, "userId") // From setupDb()
       .withOutput(tokenCount);
   Error countError = connection->execute(countQuery);
   REQUIRE_FALSE(countError);
   REQUIRE(tokenCount == numTokens);
   
   int cookieCount = 0;
   Query cookieCountQuery = connection->query(
       "SELECT COUNT(*) FROM rpc_cookies")
       .withOutput(cookieCount);
   Error cookieCountError = connection->execute(cookieCountQuery);
   REQUIRE_FALSE(cookieCountError);
   REQUIRE(cookieCount == numTokens);
}

TEST_CASE("RefreshTokenStore - RPC cookie is cascade deleted with token")
{
   setupDb();
   REQUIRE_FALSE(setupSecureCookie());

   RefreshTokenStore store(getTestDatabaseConnection);

   // Create token and RPC cookie
   std::string uuid = "uuid-rpc";
   std::string sessionId = "session-rpc";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("test-user", uuid, sessionId, expiry);
   REQUIRE(tokenResult);
   RefreshToken token = tokenResult.value();
   
   core::http::Cookie rpcCookie = sessionRefreshTokenManager().createRpcCookie(
       "test-user", uuid);
   rpcCookie.setExpires(boost::posix_time::hours(2));
   
   auto result = store.associateWithId(token, rpcCookie);
   REQUIRE(result);
   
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
   REQUIRE_FALSE(error);
   
   // Test RPC cookie hash generation
   auto expectedHash = AuthTokenStore::hashToken(rpcCookie.value());
   REQUIRE(expectedHash);
   REQUIRE(dbCookieHash == expectedHash.value());
   
   // Test foreign key relationship between tokens and RPC cookies
   REQUIRE(dbRefreshTokenKey == token.refreshTokenKey);
   REQUIRE(dbUserId == 1); // From setupDb()
   REQUIRE(dbExpiresAt.has_value());
   REQUIRE(dbStatus == "active");
   
   // Test cascade behavior - when token is deleted, RPC cookie should be cascade deleted
   Error deleteError = store.deleteToken(token.refreshTokenKey);
   REQUIRE_FALSE(deleteError);
   
   // Verify token is deleted
   std::string tokenCheck;
   Query tokenQuery = connection->query(
       "SELECT refresh_token_key FROM session_refresh_tokens WHERE refresh_token_key = :key")
       .withInput(token.refreshTokenKey, "key")
       .withOutput(tokenCheck);
   error = connection->execute(tokenQuery);
   REQUIRE_FALSE(error);
   REQUIRE(tokenCheck.empty());
   
   // RPC cookie should also be cascade deleted
   std::string cookieCheck;
   Query cookieCheckQuery = connection->query(
       "SELECT rpc_cookie_hash FROM rpc_cookies WHERE refresh_token_key = :key")
       .withInput(token.refreshTokenKey, "key")
       .withOutput(cookieCheck);
   error = connection->execute(cookieCheckQuery);
   REQUIRE_FALSE(error);
   REQUIRE(cookieCheck.empty());
}

} // namespace tests
} // namespace rpc_refresh
} // namespace session
} // namespace server
} // namespace rstudio
