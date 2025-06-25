/*
 * ServerDatabaseOverlay.cpp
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

#include <server_core/ServerDatabaseOverlay.hpp>

namespace rstudio {
namespace server_core {
namespace database {
namespace overlay {

using namespace core;
using namespace core::database;

namespace {

constexpr const int kDefaultNodeCheckinMinutes = 5;

} // anonymous namespace

// Forward declaration of readOptions
core::Error readOptions(const std::string& databaseConfigFile,
                        const boost::optional<core::system::User>& databaseFileUser,
                        core::database::ConnectionOptions* pOptions,
                        const std::string forceDatabaseProvider = "");

// This function will shell out the command passed in adding the database
// connection string obtained from the current database configuration as the
// first argument after the command. This is necessary to deal with encrypted
// passwords and URI-based connection strings when doing a SQLite-to-Postgres
// migration.
// This call will override the configured database provider assuming it to be
// sqlite for all commands except `psql`. This prevents naive ways to obtain
// the decrypted password (e.g., echo) and makes the migration easier to use, 
// since it no longer depends on the currently configured database provider.
core::Error execute(const std::string& databaseConfigFile,
                    const boost::optional<core::system::User>& databaseFileUser,
                    std::string_view command)
{
   std::string databaseProvider = boost::starts_with(command, "psql")
      ? kDatabaseProviderPostgresql
      : kDatabaseProviderSqlite;

   ConnectionOptions options;
   Error error = readOptions(databaseConfigFile, databaseFileUser, &options, databaseProvider);
   if (error)
      return error;

   std::string connectionString;
   std::string pgPassword;
   error = validateOptions(options, &connectionString, &pgPassword);
   if (error)
      return error;

   // For Postgres, have the decrypted password as an environment variable
   // and the quoted connection string as the first argument to the command.
   if (databaseProvider == kDatabaseProviderPostgresql)
   {
      command = "PGPASSWORD=" + pgPassword + " " + command;
      boost::replace_first(command, "psql ", "psql \"" + connectionString + "\" ");
   }
   // For SQLite just append the connection string to the command.
   else
   {
      command += " " + connectionString;
   }

   // purposely using a direct system call to KISS and get stdin/stdout/stderr piping for free
   return systemError(::system(command.c_str()), ERROR_LOCATION);
}

int getNodeCheckinMinutes()
{
   return kDefaultNodeCheckinMinutes;
}

} // namespace overlay
} // namespace database
} // namespace server_core
} // namespace rstudio
