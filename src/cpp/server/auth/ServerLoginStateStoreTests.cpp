/*
 * ServerLoginStateStoreTests.cpp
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

#include <server/auth/ServerLoginStateStore.hpp>

#include "../ServerDatabaseTests.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace rstudio::server::auth::common;
using namespace rstudio::server::test;

namespace {

void run(boost::shared_ptr<IConnection> connection)
{
   SECTION("Login state can be stored and verified")
   {
      std::string state;
      const boost::posix_time::ptime expiry =
         boost::posix_time::second_clock::universal_time() +
         boost::posix_time::hours(1);
      REQUIRE_FALSE(storeLoginState("/uri", true, expiry, &state, connection));
      CHECK_FALSE(state.empty());

      std::string uri;
      bool staySignedIn, exists;
      REQUIRE_FALSE(verifyLoginState(state, &uri, &staySignedIn, &exists,
                                     connection));
      CHECK(exists);
      CHECK(uri == "/uri");
      CHECK(staySignedIn);

      // Repeat lookups fail.
      REQUIRE_FALSE(verifyLoginState(state, &uri, &staySignedIn, &exists,
                                     connection));
      CHECK_FALSE(exists);
   }

   SECTION("Expired login state cannot be retrieved")
   {
      std::string state;
      const boost::posix_time::ptime expiry =
         boost::posix_time::second_clock::universal_time() -
         boost::posix_time::hours(1);
      REQUIRE_FALSE(storeLoginState("/uri", true, expiry, &state, connection));
      CHECK_FALSE(state.empty());

      std::string uri;
      bool staySignedIn, exists;
      REQUIRE_FALSE(verifyLoginState(state, &uri, &staySignedIn, &exists,
                                     connection));
      CHECK_FALSE(exists);
   }
}

} // anonymous namespace

TEST_CASE("Login State (Sqlite)", "[database][integration][sqlite]")
{
   FilePath dbPath;
   REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
   boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);
   run(connection);

   REQUIRE_FALSE(dbPath.removeIfExists());
}

TEST_CASE("Login State (Postgres)", "[database][integration][.postgres]")
{
   boost::shared_ptr<IConnection> connection = initializePostgresqlDatabase();
   run(connection);
}
