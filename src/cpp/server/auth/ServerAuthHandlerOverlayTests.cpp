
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
std::string USER = "fakeuser";
std::string USER_LOCKED = "lockeduser";

std::string random_string(std::size_t length)
{
    const std::string CHARACTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

    std::random_device random_device;
    std::mt19937 generator(random_device());
    std::uniform_int_distribution<> distribution(0, CHARACTERS.size() - 1);

    std::string random_string;

    for (std::size_t i = 0; i < length; ++i)
    {
        random_string += CHARACTERS[distribution(generator)];
    }

    return random_string;
}

Error addUserToDb(boost::shared_ptr<core::database::IConnection> connection, std::string userName, int locked = 0) {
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

void setupDb(boost::filesystem::path tmpFilePath) {
   // initialize the sqlite database to a local file
   std::string finalPath = FilePath(boost::filesystem::canonical(tmpFilePath).string())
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

   REQUIRE_FALSE(addUserToDb(connection, USER));
   REQUIRE_FALSE(addUserToDb(connection, USER_LOCKED, 1));
}

void setupFileSystem(boost::filesystem::path tmpFilePath) {
   // this is intented to emulate what the internal session information looks like on the file system 
   FilePath LOCKED_USER_SESSIONS = FilePath(boost::filesystem::canonical(tmpFilePath).string())
      .completeChildPath("sessions")
      .completeChildPath(USER_LOCKED);

   boost::filesystem::create_directories(LOCKED_USER_SESSIONS.getAbsolutePath());

   for (int i = 0; i < 3; i++) {
      std::string fakeSessionPath = LOCKED_USER_SESSIONS.completeChildPath(random_string(8)).getAbsolutePath();
      std::ofstream output (fakeSessionPath);
      output << "some content";
      output.close();
   }  
}

boost::filesystem::path setUpTests() {
   static boost::filesystem::path tempPath = boost::filesystem::temp_directory_path().append(random_string(8));
   boost::filesystem::create_directory(tempPath);
   setupFileSystem(tempPath);
   setupDb(tempPath);
   return tempPath;
}

void cleanUpTests(boost::filesystem::path tmpFilePath) {
    FilePath(tmpFilePath.string()).remove();
}
   
} // anonymous namespace

test_context("Server Auth Handler Overlay Tests")
{
   test_that("success - can delete a user that doesn't exist without error")
   {
      boost::filesystem::path tmpDir = setUpTests();

      boost::asio::io_service ioService;
      REQUIRE_FALSE(deleteUser(ioService, "abc", true));

      cleanUpTests(tmpDir);
   }

   test_that("success - can delete a locked user")
   {
      boost::filesystem::path tmpDir = setUpTests();

      boost::asio::io_service ioService;
      REQUIRE_FALSE(deleteUser(ioService, USER_LOCKED, true));

      cleanUpTests(tmpDir);
   }  

   test_that("failure - cannot delete an unlocked user")
   {
      boost::filesystem::path tmpDir = setUpTests();

      boost::asio::io_service ioService;
      Error error = deleteUser(ioService, USER, true);
      REQUIRE(error);

      cleanUpTests(tmpDir);
   }  
}
}
}
}
