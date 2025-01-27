/*
 * DbMigrateProcessOptions.hpp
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

#include <core/Database.hpp>
#include <core/system/Types.hpp>
#include <core/Result.hpp>
#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace db {

static constexpr const char* kUserServiceDbConnStrEnvVar =
    "WORKBENCH_DB_CONNECTION_STRING";

core::Result<std::string> padPostgresPassword(const std::string& dbPassword);

core::Result<std::string> configureProcessDbOptions(
    const core::database::ConnectionOptions& databaseOptions,
    const core::database::Driver driver,
    std::vector<std::string>& args,
    core::system::Options& env);

class DbMigrateProcessOptions
{
 public:
   core::Error configure(
      const std::string logFilePath,
      const core::database::SqliteConnectionOptions& sqliteOptions,
      const core::database::PostgresqlConnectionOptions& postgresqlOptions);
   const core::system::Options& environment() const;
   const std::vector<std::string>& args() const;
   const std::string& postgresPassword() const;

 private:
   core::system::Options environment_;
   std::vector<std::string> args_;
   std::string postgresPassword_{""};
};

} // namespace db
} // namespace server
} // namespace rstudio
