/*
 * ServerAuthHandlerOverlayTests.cpp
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

#include <iostream>

#include <gtest/gtest.h>
#include <core/Database.hpp>
#include <boost/filesystem.hpp>
#include <shared_core/FilePath.hpp>
#include <server_core/ServerDatabase.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <core/FileLock.hpp>

#include <fstream>

#include <core/system/System.hpp>
#include <core/FileSerializer.hpp>

#include <server/auth/ServerAuthHandlerOverlay.hpp>

using namespace rstudio::core;
using namespace rstudio::server_core::database;
using namespace rstudio::core::database;
using namespace rstudio::server::auth::handler::overlay;

namespace rstudio {
namespace server {
namespace auth {

namespace handler {

namespace overlay {

// This signature is to enable unit testing. Do not use this in production code.
// Use `unsigned int getNamedUserLimit()` instead.
unsigned int getNamedUserLimit(int userLimit, bool strictEnforcement);

} // namespace overlay
} // namespace handler

namespace {

// Test fixture for auth handler overlay tests
class AuthHandlerOverlayTestFixture : public ::testing::Test {
protected:
   boost::filesystem::path tempPath;

   void SetUp() override {
      LOG_DEBUG_MESSAGE("Starting test fixture.");
      tempPath = boost::filesystem::temp_directory_path() / boost::filesystem::unique_path();
      boost::filesystem::create_directory(tempPath);

      std::string sqlLightConfigPath = FilePath(boost::filesystem::canonical(tempPath).string())
         .completeChildPath("database.conf")
         .getAbsolutePath();

      std::ofstream output(sqlLightConfigPath);
      output << "provider=sqlite\n";
      output << "directory=" + tempPath.string() + "\n";
      output.close();

      rstudio::server_core::database::initialize(sqlLightConfigPath);

      // add tables to the sqlite database
      core::FilePath workingDir = system::currentWorkingDir(system::currentProcessId());
      core::FilePath createDbPath = workingDir.completeChildPath("db/CreateTables.sqlite");
      std::string createDbStr;
      ASSERT_FALSE(core::readStringFromFile(createDbPath, &createDbStr)) << "Failed to read db/CreateTables.sqlite. Make sure to run tests from src/cpp/server directory";
      boost::shared_ptr<core::database::IConnection> connection = getConnection();
      ASSERT_FALSE(connection->executeStr(createDbStr));

      LOG_DEBUG_MESSAGE("Using sqlite db at " + sqlLightConfigPath);
   }

   void TearDown() override {
      FilePath(tempPath.string()).remove();
   }

   Error addUser(std::string userName, int locked = 0) {
      boost::shared_ptr<core::database::IConnection> connection = getConnection();
      int admin = 0;
      Query insertQuery = connection->query(
         "INSERT INTO licensed_users (user_name, user_id, locked, last_sign_in, is_admin, email, posix_name, display_name, shadow, homedir) "
         "VALUES (:un, :ui, :lk, '', :ia, '', :pn, :dn, '', '')")
            .withInput(userName)
            .withInput(1)
            .withInput(locked)
            .withInput(admin)
            .withInput(userName)
            .withInput(userName);

      return connection->execute(insertQuery);
   }

   bool userExists(std::string userName) {
      boost::shared_ptr<core::database::IConnection> connection = getConnection();
      int userCount = -1;
      Query userQuery = connection->query("SELECT count(*) FROM licensed_users WHERE posix_name = :user")
            .withInput(userName)
            .withOutput(userCount);

      connection->execute(userQuery);
      return userCount != 0;
   }
};

} // anonymous namespace


TEST_F(AuthHandlerOverlayTestFixture, CannotDeleteNonexistentUser) {
   boost::asio::io_context ioContext;
   
   EXPECT_TRUE(deleteUser(ioContext, "abc", true));
}


TEST_F(AuthHandlerOverlayTestFixture, CanDeleteLockedUser) {
   std::string lockedUser = "lockeduser";
   addUser(lockedUser, 1);
   boost::asio::io_context ioContext;

   EXPECT_FALSE(deleteUser(ioContext, lockedUser, true));

   EXPECT_FALSE(userExists(lockedUser));
}


TEST_F(AuthHandlerOverlayTestFixture, CannotDeleteUnlockedUser) {
   std::string unlockedUser = "unlockeduser";
   addUser(unlockedUser);
   boost::asio::io_context ioContext;

   EXPECT_TRUE(deleteUser(ioContext, unlockedUser, true));

   EXPECT_TRUE(userExists(unlockedUser));
}


TEST(NamedUserLimitsTest, CalculatesCorrectLimits) {
   // No limit set, not strict, so should return 0
   EXPECT_EQ(getNamedUserLimit(0, false), 0U);
   // No limit set, strict, should still return 0
   EXPECT_EQ(getNamedUserLimit(0, true), 0U);

   // Limit set, < 10, not strict, so should return 2x
   EXPECT_EQ(getNamedUserLimit(8, false), 16U);
   // Limit set, < 10, strict, so should return 5
   EXPECT_EQ(getNamedUserLimit(7, true), 7U);

   // Limit set, > 10, not strict, so should return x+10
   EXPECT_EQ(getNamedUserLimit(15, false), 25U);
   EXPECT_EQ(getNamedUserLimit(234, false), 244U);
   // Limit set, > 10, strict, so should return x
   EXPECT_EQ(getNamedUserLimit(36, true), 36U);
}

} // namespace auth
} // namespace server
} // namespace rstudio
