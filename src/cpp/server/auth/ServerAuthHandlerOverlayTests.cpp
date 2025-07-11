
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


#include <tests/TestThat.hpp>
#include <core/Database.hpp>
#include <boost/filesystem.hpp>
#include <shared_core/FilePath.hpp>
#include <server_core/ServerDatabase.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <core/FileLock.hpp>

#include <fstream>

#include <core/system/System.hpp>
#include <core/FileSerializer.hpp>

#include "../include/server/auth/ServerAuthHandlerOverlay.hpp"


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

}
}


namespace {



class TestFixture {
   private:
      boost::filesystem::path tempPath;

  public:
   TestFixture() : tempPath(boost::filesystem::temp_directory_path() / boost::filesystem::unique_path()) {
      LOG_DEBUG_MESSAGE("Starting test fixture.");
      boost::filesystem::create_directory(tempPath);

      std::string sqlLightConfigPath = FilePath(boost::filesystem::canonical(tempPath).string())
         .completeChildPath("database.conf")
         .getAbsolutePath();

      std::ofstream output (sqlLightConfigPath);
      output << "provider=sqlite\n";
      output << "directory=" + tempPath.string() + "\n";
      output.close();

      rstudio::server_core::database::initialize(sqlLightConfigPath);

      // add tables to the sqlite database
      core::FilePath workingDir = system::currentWorkingDir(system::currentProcessId());
      core::FilePath createDbPath = workingDir.completeChildPath("db/CreateTables.sqlite");
      std::string createDbStr;
      REQUIRE_FALSE(core::readStringFromFile(createDbPath, &createDbStr));
      boost::shared_ptr<core::database::IConnection> connection = getConnection();
      REQUIRE_FALSE(connection->executeStr(createDbStr));

      LOG_DEBUG_MESSAGE("Using sqlite db at "+ sqlLightConfigPath);
   }

   ~TestFixture() {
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


TEST_CASE_METHOD(TestFixture, "falure - cannot delete a user that doesn't exist")
{
   boost::asio::io_context ioContext;

   REQUIRE(deleteUser(ioContext, "abc", true));
}

TEST_CASE_METHOD(TestFixture, "success - can delete a locked user")
{
   std::string lockedUser = "lockeduser";
   addUser(lockedUser, 1);
   boost::asio::io_context ioContext;

   REQUIRE_FALSE(deleteUser(ioContext, lockedUser, true));

   REQUIRE_FALSE(userExists(lockedUser));
}  

TEST_CASE_METHOD(TestFixture, "failure - cannot delete an unlocked user")
{
   std::string unlockedUser = "unlockeduser";
   addUser(unlockedUser);
   boost::asio::io_context ioContext;

   REQUIRE(deleteUser(ioContext, unlockedUser, true));

   REQUIRE(userExists(unlockedUser));
} 

TEST_CASE("named user limits")
{
   // No limit set, not strict, so should return 0
   REQUIRE(getNamedUserLimit(0, false) == 0);
   // No limit set, strict, should still return 0
   REQUIRE(getNamedUserLimit(0, true) == 0);

   // Limit set, < 10, not strict, so should return 2x
   REQUIRE(getNamedUserLimit(8, false) == 16);
   // Limit set, < 10, strict, so should return 5
   REQUIRE(getNamedUserLimit(7, true) == 7);

   // Limit set, > 10, not strict, so should return x+10
   REQUIRE(getNamedUserLimit(15, false) == 25);
   REQUIRE(getNamedUserLimit(234, false) == 244);
   // Limit set, > 10, strict, so should return x
   REQUIRE(getNamedUserLimit(36, true) == 36);
}

}
}
}
