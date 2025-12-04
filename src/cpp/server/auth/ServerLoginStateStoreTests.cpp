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

#include <gtest/gtest.h>

#include <server/auth/ServerLoginStateStore.hpp>

#include "../ServerDatabaseTests.hpp"

#include <cstdlib>

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace rstudio::server::auth::common;
using namespace rstudio::server::test;

namespace {

void run(boost::shared_ptr<IConnection> connection)
{
   // Login state can be stored and verified
   {
      std::string state;
      const boost::posix_time::ptime expiry =
         boost::posix_time::second_clock::universal_time() +
         boost::posix_time::hours(1);
      ASSERT_FALSE(storeLoginState("/uri", true, expiry, &state, connection));
      EXPECT_FALSE(state.empty());

      std::string uri;
      bool staySignedIn, exists;
      ASSERT_FALSE(verifyLoginState(state, &uri, &staySignedIn, &exists,
                                    connection));
      EXPECT_TRUE(exists);
      EXPECT_TRUE(uri == "/uri");
      EXPECT_TRUE(staySignedIn);

      // Repeat lookups fail.
      ASSERT_FALSE(verifyLoginState(state, &uri, &staySignedIn, &exists,
                                    connection));
      EXPECT_FALSE(exists);
   }

   // Expired login state cannot be retrieved
   {
      std::string state;
      const boost::posix_time::ptime expiry =
         boost::posix_time::second_clock::universal_time() -
         boost::posix_time::hours(1);
      ASSERT_FALSE(storeLoginState("/uri", true, expiry, &state, connection));
      EXPECT_FALSE(state.empty());

      std::string uri;
      bool staySignedIn, exists;
      ASSERT_FALSE(verifyLoginState(state, &uri, &staySignedIn, &exists,
                                    connection));
      EXPECT_FALSE(exists);
   }
}

} // anonymous namespace

TEST(LoginStateTest, Sqlite)
{
   FilePath dbPath;
   ASSERT_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
   auto connectionResult = initializeSQLiteDatabase(dbPath);
   ASSERT_TRUE(connectionResult);
   boost::shared_ptr<IConnection> connection = connectionResult.value();
   run(connection);

   ASSERT_FALSE(dbPath.removeIfExists());
}

TEST(LoginStateTest, Postgres)
{
   if (!std::getenv("POSTGRES_ENABLED") || std::string(std::getenv("POSTGRES_ENABLED")) != "1")
   {
      GTEST_SKIP() << "Skipping Postgres tests as POSTGRES_ENABLED is not set";
   }

   auto connectionResult = initializePostgresqlDatabase();
   ASSERT_TRUE(connectionResult);
   boost::shared_ptr<IConnection> connection = connectionResult.value();
   run(connection);
}
