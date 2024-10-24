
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
#include <filesystem>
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
namespace {

std::string SQL_LITE_DB_NAME = "auth-overlay.sqlite";


class TestFixture {
   private:
      boost::filesystem::path tempPath;
      AuthHandlerOptions authHandlerOptions;

  public:

   TestFixture() : tempPath(boost::filesystem::temp_directory_path() / boost::filesystem::unique_path())
   {
      boost::filesystem::create_directory(tempPath);

      authHandlerOptions = AuthHandlerOptions {
         .userProvisionEnabled = false,
         .userProvisioningRegisterOnFirstLogin = false,
         .sharedStoragePath = tempPath.string()
      };

      std::string finalPath = FilePath(boost::filesystem::canonical(tempPath).string())
         .completeChildPath(SQL_LITE_DB_NAME)
         .getAbsolutePath();
      core::database::SqliteConnectionOptions connectionOptions = core::database::SqliteConnectionOptions(finalPath);
      connectionOptions.poolSize = 1;
      initializeFromOptions(connectionOptions);

      // add tables to the sqlite database
      core::FilePath workingDir = system::currentWorkingDir(system::currentProcessId());
      core::FilePath createDbPath = workingDir.completeChildPath("db/CreateTables.sqlite");
      std::string createDbStr;
      REQUIRE_FALSE(core::readStringFromFile(createDbPath, &createDbStr));
      boost::shared_ptr<core::database::IConnection> connection = getConnection();
      REQUIRE_FALSE(connection->executeStr(createDbStr));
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
   
   void addSessions(std::string userName) {
      // this is intented to emulate what the internal session information looks like on the file system 
      FilePath userSessions = FilePath(boost::filesystem::canonical(tempPath).string())
         .completeChildPath("sessions")
         .completeChildPath(userName);

      boost::filesystem::create_directories(userSessions.getAbsolutePath());

      std::string hashes[3] = {"adsfc", "ghdfr", "cfsdvdf"};
      for(auto h : hashes) {
         std::string fakeSessionPath = userSessions.completeChildPath(h).getAbsolutePath();
         std::ofstream output (fakeSessionPath);
         output << "some content";
         output.close();
      }
   }

   bool sessionsExist(std::string userName) {
      // this is intented to emulate what the internal session information looks like on the file system 
      FilePath userSessions = FilePath(boost::filesystem::canonical(tempPath).string())
         .completeChildPath("sessions")
         .completeChildPath(userName);

      return userSessions.exists();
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

   AuthHandlerOptions getAuthHandlerOptions () {
      return authHandlerOptions;
   }

   boost::filesystem::path getTempPath() {
      return tempPath;
   }
 };

} // anonymous namespace


TEST_CASE_METHOD(TestFixture, "success - can delete a user that doesn't exist without error")
{
   boost::asio::io_service ioService;

   REQUIRE_FALSE(deleteUser(ioService, "abc", getAuthHandlerOptions(), true));
}

TEST_CASE_METHOD(TestFixture, "success - can delete a locked user")
{
   std::string lockedUser = "lockeduser";
   addUser(lockedUser, 1);
   addSessions(lockedUser);
   boost::asio::io_service ioService;

   REQUIRE_FALSE(deleteUser(ioService, lockedUser, getAuthHandlerOptions(), true));

   REQUIRE_FALSE(sessionsExist(lockedUser));
   REQUIRE_FALSE(userExists(lockedUser));
}  

TEST_CASE_METHOD(TestFixture, "failure - cannot delete an unlocked user")
{
   std::string unlockedUser = "unlockeduser";
   addUser(unlockedUser);
   addSessions(unlockedUser);
   boost::asio::io_service ioService;

   REQUIRE(deleteUser(ioService, unlockedUser, getAuthHandlerOptions(), true));

   REQUIRE(sessionsExist(unlockedUser));
   REQUIRE(userExists(unlockedUser));
} 

}
}
}
