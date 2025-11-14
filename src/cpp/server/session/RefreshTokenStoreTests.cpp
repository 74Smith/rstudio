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
#include <boost/filesystem.hpp>
#include <tests/vendor/catch.hpp>

#include <server/session/RefreshTokenStore.hpp>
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
   connection->executeStr("DELETE FROM session_refresh_tokens");
}
}

TEST_CASE("RefreshTokenStore - allocateToken creates token in memory")
{
   setupDb();

   RefreshTokenStore store(getTestDatabaseConnection);

   std::string uuid = "uuid-123";
   std::string sessionId = "test-session-123";
   boost::posix_time::ptime expiry = boost::posix_time::second_clock::universal_time() + boost::posix_time::hours(24);
   auto tokenResult = store.allocateToken("testuser", uuid, sessionId, expiry);

   REQUIRE(tokenResult);
   RefreshToken token = tokenResult.value();
   REQUIRE_FALSE(token.plainTextToken.empty());
   REQUIRE(token.username == "testuser");
   REQUIRE(token.expiresAt == expiry);
   REQUIRE(token.tokenStatus == "active");
   REQUIRE(token.refreshTokenKey == AuthTokenStore::hashToken(token.plainTextToken).value());
   REQUIRE(token.jobUuid == uuid);
   REQUIRE(token.sessionId == sessionId);
}

} // namespace tests
} // namespace rpc_refresh
} // namespace session
} // namespace server
} // namespace rstudio
