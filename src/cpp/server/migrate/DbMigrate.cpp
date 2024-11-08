/*
 * DbMigrate.cpp
 *
 * Copyright (C) 2024 by Posit Software, PBC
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

#include <core/Log.hpp>
#include <core/LogOptions.hpp>
#include <core/CrashHandler.hpp>
#include <core/FileUtils.hpp>

#include <server_core/ServerDatabase.hpp>
#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include "DbMigrateProcessOptions.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace db {

namespace server_coredb = rstudio::server_core::database;

Error runDatabaseMigration(const std::string& databaseConfigFile, 
                           const boost::optional<system::User>& databaseFileUser)
{

   // `readOptions` only gets one provider at a time and I'm not going
   // to modify that behavior, so we run `readOptions` twice and
   // force the providers for each one
   ConnectionOptions sqliteOptions;
   Error error = server_coredb::readOptions(
      databaseConfigFile,
      databaseFileUser,
      &sqliteOptions,
      server_coredb::kDatabaseProviderSqlite);
   if (error)
      return error;

   ConnectionOptions pgOptions;
   error = server_coredb::readOptions(
      databaseConfigFile,
      databaseFileUser,
      &pgOptions,
      server_coredb::kDatabaseProviderPostgresql);
   if (error)
      return error;
   
   DbMigrateProcessOptions migrateOptions;
   std::string logFilePath = log::LogOptions::defaultLogDirectory().completeChildPath("migrate.log").getAbsolutePath();
   error = migrateOptions.configure(
      logFilePath,
      boost::get<SqliteConnectionOptions>(sqliteOptions),
      boost::get<PostgresqlConnectionOptions>(pgOptions));
   if (error)
      return error;

   FilePath migrateProgramPath = getServerPathOption(kServerDbMigratePathOption);
   
   // purposely using a direct system call to KISS and get stdin/stdout/stderr piping for free
   // I plagiarized this from ServerDatabase.cpp and it works perfectly
   std::string command = ""; 
   for (auto envOption : migrateOptions.environment()) 
   {
      command = envOption.first + "=\"" + envOption.second + "\" " + command;
   }
   
   command = command + migrateProgramPath.getAbsolutePath();
   for (auto arg : migrateOptions.args())
   {
      command = command + " " + arg;
   }
   
   error = systemError(::system(command.c_str()), ERROR_LOCATION);
   
   if (error) 
      return error;

   return Success();
}

} // namespace db
} // namespace server
} // namespace rstudio
