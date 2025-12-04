/*
 * ServerDatabaseTests.hpp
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

#include <core/Database.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/System.hpp>
#include <core/Result.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace test {

inline Result<boost::shared_ptr<core::database::IConnection>> initializeSQLiteDatabase(core::FilePath dbPath)
{
   Error error = dbPath.removeIfExists();
   if (error)
      return Unexpected(error);

   core::database::SqliteConnectionOptions options = core::database::SqliteConnectionOptions(dbPath.getAbsolutePath());
   boost::shared_ptr<core::database::IConnection> connection;
   error = connect(options, &connection);
   if (error)
      return Unexpected(error);

   core::FilePath workingDir = system::currentWorkingDir(system::currentProcessId());
   core::FilePath createDbPath = workingDir.completeChildPath("db/CreateTables.sqlite");
   std::string createDbStr;
   error = core::readStringFromFile(createDbPath, &createDbStr);
   if (error)
      return Unexpected(error);

   error = connection->executeStr(createDbStr);
   if (error)
      return Unexpected(error);

   return connection;
}

inline Result<boost::shared_ptr<core::database::IConnection>> initializePostgresqlDatabase()
{
   core::database::PostgresqlConnectionOptions options;
   options.connectionTimeoutSeconds = 10;
   const char* dbName = std::getenv("RSTUDIO_TEST_DB_NAME");
   options.database = (dbName) ? dbName : "rstudio_test";
   const char* dbHost = std::getenv("RSTUDIO_TEST_DB_HOST");
   options.host = (dbHost) ? dbHost : "localhost";
   const char* dbUser = std::getenv("RSTUDIO_TEST_DB_USER");
   options.username = (dbUser) ? dbUser : "postgres";
   const char* dbPass = std::getenv("RSTUDIO_TEST_DB_PASS");
   options.password = (dbPass) ? dbPass : "postgres";

   // Establish the connection
   boost::shared_ptr<core::database::IConnection> connection;
   Error error = core::database::connect(options, &connection);
   if (error) 
      return Unexpected(error);

   // Drop all database info in our test database
   connection->executeStr("DROP SCHEMA public CASCADE;");
   connection->executeStr("CREATE SCHEMA public;");
   connection->executeStr("GRANT ALL ON SCHEMA public TO "+options.username+";");
   connection->executeStr("GRANT ALL ON SCHEMA public TO public");

   // Execute the create db script
   core::FilePath workingDir = system::currentWorkingDir(system::currentProcessId());
   core::FilePath createDbPath = workingDir.completeChildPath("db/CreateTables.postgresql");
   std::string createDbStr;
   error = readStringFromFile(createDbPath, &createDbStr);
   if (error) 
      return Unexpected(error);

   connection->executeStr("BEGIN TRANSACTION");
   error = connection->executeStr(createDbStr);
   if (error) 
      return Unexpected(error);

   connection->executeStr("COMMIT");

   return connection;
}

} // namespace test
} // namespace server
} // namespace rstudio
