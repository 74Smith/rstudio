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
#include <boost/filesystem.hpp>
#include <tests/vendor/catch.hpp>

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
namespace tests {

boost::shared_ptr<IConnection> getTestDatabaseConnection()
{
   const char* dbProvider = std::getenv("RSTUDIO_TEST_DATABASE_PROVIDER");
   if (dbProvider != nullptr && std::string(dbProvider) == std::string("postgresql")) {
      static boost::shared_ptr<IConnection> connection = rstudio::server::test::initializePostgresqlDatabase();
      return connection;
   } else {
      static boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
      static FilePath dbPath = FilePath(boost::filesystem::canonical(tempPath).string())
         .completeChildPath("session-refresh-token-manager-test.sqlite");
      static boost::shared_ptr<IConnection> connection = rstudio::server::test::initializeSQLiteDatabase(dbPath);
      return connection;
   }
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
      FAIL(error.asString());
   }

   // Add a test session
   Query insertSession = connection->query(
      "INSERT INTO active_session_metadata (session_id, user_id, workbench, created, last_used, activity_state, label, launch_parameters) "
      "VALUES ('test-session-123', 1, 'rstudio', '2025-01-01T00:00:00Z', '2025-01-01T00:00:00Z', 'running', 'Test Session', '{}')");
   error = connection->execute(insertSession);
   if (error)
   {
      FAIL(error.asString());
   }
}

TEST_CASE("SessionRefreshTokenManager - createTokenForSession creates token successfully")
{
   setupDb();

   AuthTokenStore tokenStore(getTestDatabaseConnection);
   SessionRefreshTokenManager manager(getTestDatabaseConnection, 
                                      [&tokenStore]() -> auth::api::IAuthTokenStore& { return tokenStore; });

   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24 * 365);

   auto result = manager.createTokenForSession("test-user", "test-session-123", expiry);

   REQUIRE_FALSE(!result);
   REQUIRE_FALSE(result.value().empty());
}

TEST_CASE("SessionRefreshTokenManager - getActiveTokenForSession retrieves created token")
{
   setupDb();

   AuthTokenStore tokenStore(getTestDatabaseConnection);
   SessionRefreshTokenManager manager(getTestDatabaseConnection, 
                                      [&tokenStore]() -> auth::api::IAuthTokenStore& { return tokenStore; });

   // Create token
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24 * 365);
   std::string sessionId = "test-session-123";
   std::string username = "test-user";
   auto token = manager.allocateToken(username, sessionId, expiry);
   REQUIRE_FALSE(!token);

   auto tokenHash = manager.recordTokenForSession(token.value(), sessionId);

   // Retrieve token
   auto tokenResult = manager.getActiveTokenForSession(sessionId);

   REQUIRE_FALSE(manager.isTokenRevoked(tokenResult.value().key).value());

   REQUIRE_FALSE(!tokenResult);
   REQUIRE(tokenResult.value().apiTokenType == ApiTokenType::SESSION_REFRESH);
   REQUIRE(tokenResult.value().name == (kRpcSessionRefreshTokenPrefix + token.value().identity));
}

} // namespace tests
} // namespace session
} // namespace server
} // namespace rstudio
