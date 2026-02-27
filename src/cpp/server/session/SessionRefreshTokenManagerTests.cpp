/*
 * SessionRefreshTokenManagerTests.cpp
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
#include <core/system/encryption/Encryption.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <boost/filesystem.hpp>
#include <gtest/gtest.h>

#include <server/session/SessionRefreshTokenManager.hpp>
#include <server/auth/api/AuthTokenStore.hpp>

#include "../ServerDatabaseTests.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace rstudio::server::session;
using namespace rstudio::server::auth::api;

namespace rstudio {
namespace server {
namespace session {
namespace rpc_refresh {
namespace tests {

namespace {
boost::shared_ptr<IConnection> getTestDatabaseConnection()
{
   static boost::shared_ptr<IConnection> connection;
   if (connection)
      return connection;

   const char* dbProvider = std::getenv("RSTUDIO_TEST_DATABASE_PROVIDER");
   if (dbProvider != nullptr && std::string(dbProvider) == std::string("postgresql")) {
      auto connectionResult = rstudio::server::test::initializePostgresqlDatabase();
      connection = connectionResult ? connectionResult.value() : nullptr;
   } else {
      boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
      FilePath dbPath = FilePath(boost::filesystem::canonical(tempPath).string())
         .completeChildPath("session-refresh-token-manager-test.sqlite");
      auto connectionResult = rstudio::server::test::initializeSQLiteDatabase(dbPath);
      if (!connectionResult)
      {
         std::string msg = "Unable to initialize sqlite database at path: " + dbPath.getAbsolutePath();
         std::cerr << msg << std::endl;
      }
         
      connection = connectionResult ? connectionResult.value() : nullptr;
   }
   return connection;
}

void setupDb()
{
   auto connection = getTestDatabaseConnection();
   connection->executeStr("DELETE FROM refresh_token_rpc_cookies");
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
      FAIL() << error.asString();
   }

   // Add a test session
   Query insertSession = connection->query(
      "INSERT INTO active_session_metadata (session_id, user_id, workbench, created, last_used, activity_state, label, launch_parameters) "
      "VALUES ('test-session-123', 1, 'rstudio', '2025-01-01T00:00:00Z', '2025-01-01T00:00:00Z', 'running', 'Test Session', '{}')");
   error = connection->execute(insertSession);
   if (error)
   {
      FAIL() << error.asString();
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

TEST(SessionRefreshTokenManager, CreateTokenForSessionCreatesTokenSuccessfully)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   AuthTokenStore tokenStore(getTestDatabaseConnection);
   SessionRefreshTokenManager manager(getTestDatabaseConnection);

   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24 * 365);
   std::string jobuuid = "uuid-123";
   std::string sessionId = "test-session-123";
   std::string username = "test-user";
   auto result = manager.createTokenForSession(username, jobuuid, sessionId, expiry);

   ASSERT_TRUE(result);
   EXPECT_FALSE(result.value().refreshTokenKey.empty());
}

TEST(SessionRefreshTokenManager, GetActiveTokenForSessionRetrievesCreatedToken)
{
   setupDb();
   ASSERT_FALSE(setupSecureCookie());

   AuthTokenStore tokenStore(getTestDatabaseConnection);
   SessionRefreshTokenManager manager(getTestDatabaseConnection);

   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24 * 365);
   std::string jobuuid = "uuid-123";
   std::string sessionId = "test-session-123";
   std::string username = "test-user";
   auto token = manager.allocateToken(username, jobuuid, sessionId, expiry);
   ASSERT_TRUE(token);

   core::http::Cookie rpcCookie = manager.createRpcCookie(username, jobuuid);
   auto tokenHash = manager.recordTokenForID(token.value(), rpcCookie);

   auto tokenResult = manager.getActiveTokenForSession(sessionId);

   ASSERT_TRUE(tokenResult);
   EXPECT_EQ(tokenResult.value().jobUuid, jobuuid);
   EXPECT_EQ(tokenResult.value().sessionId, sessionId);
}

} // namespace tests
} // namespace rpc_refresh
} // namespace session
} // namespace server
} // namespace rstudio
