/*
 * DbMigrateProcessOptions.cpp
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

#include <core/LogOptions.hpp>

#include <shared_core/system/Crypto.hpp>

#include <server/ServerPaths.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <server_core/ServerDatabase.hpp>

#include "DbMigrateProcessOptions.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace db {

namespace {
// Since we base64 encode the padding for the password, we need to work
// backwords
// to determine the length of the initial padding (before encoding) to end
// up with base64 padding that is 200 bytes long.
// 200 bytes / (4 - output chars) * 3 input bytes
static constexpr const int kBase64PaddingLength = (200 / 4) * 3;
} // anonymous namespace

core::Result<std::string> padPostgresPassword(const std::string& dbPassword)
{
   // pad the db password with 200 random bytes to make it harder to see
   // in straces
   std::vector<unsigned char> padding;
   Error error = system::crypto::random(kBase64PaddingLength, padding);
   if (error)
      return Unexpected(error);
   // base64 encode the padding to avoid issues with newlines showing up in the
   // output
   std::string paddingBase64;
   error = system::crypto::base64Encode(
       padding.data(), padding.size(), paddingBase64);
   if (error)
      return Unexpected(error);
   return paddingBase64 + dbPassword;
}

Result<std::string> configureProcessDbOptions(
    const database::ConnectionOptions& databaseOptions,
    const database::Driver driver,
    std::vector<std::string>& args,
    core::system::Options& env)
{
   std::string dbPassword{""};
   if (driver == database::Driver::Sqlite)
   {
      const auto sqliteOptions =
          boost::get<database::SqliteConnectionOptions>(databaseOptions);
      args.push_back("--sqlite-file");
      args.push_back(sqliteOptions.file);
   } else if (driver == database::Driver::Postgresql)
   {
      const auto postgresqlOptions =
          boost::get<database::PostgresqlConnectionOptions>(databaseOptions);
      std::string connectionStr;
      const auto error = database::parsePostgresqlConnectionOptions(
          postgresqlOptions, &connectionStr, &dbPassword);
      if (error)
         return Unexpected(error);

      env.push_back(
          std::make_pair(kUserServiceDbConnStrEnvVar, connectionStr));

   }
   else
   {
      return Unexpected(systemError(boost::system::errc::not_supported,
                         "Unable to configure user service options, "
                         "unsupported database driver.",
                         ERROR_LOCATION));
   }
   return dbPassword;
}

Error DbMigrateProcessOptions::configure(
      const std::string logFilePath,
      const SqliteConnectionOptions& sqliteOptions,
      const PostgresqlConnectionOptions& postgresqlOptions)
{
   log::forwardLogOptionsEnvVars(&environment_);

   args_.push_back("--logfile");
   args_.push_back(logFilePath);

   auto result = configureProcessDbOptions(sqliteOptions, Driver::Sqlite, args_, environment_);
   if (!result)
      return result.error();
   result = configureProcessDbOptions(postgresqlOptions, Driver::Postgresql, args_, environment_);
   if (!result)
      return result.error();

   const auto dbPassword = result.value();
   if (!dbPassword.empty())
   {
      args_.push_back("--db-password");
      args_.push_back("interactive");
   }
   
   return Success();
}

const core::system::Options& DbMigrateProcessOptions::environment() const
{
  return environment_;
}

const std::vector<std::string>& DbMigrateProcessOptions::args() const
{
  return args_;
}

const std::string& DbMigrateProcessOptions::postgresPassword() const
{
  return postgresPassword_;
}

} // namespace db
} // namespace server
} // namespace rstudio
