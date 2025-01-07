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

#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace db {

static constexpr const char* kDbMigrateDbPasswordEnvVar =
    "WORKBENCH_DB_PASSWORD";
static constexpr const char* kDbMigrateDbUriEnvVar =
    "WORKBENCH_DB_URI";

class DbMigrateProcessOptions
{
 public:
   core::Error configure(
      const std::string logFilePath,
      const core::database::SqliteConnectionOptions& sqliteOptions,
      const core::database::PostgresqlConnectionOptions& postgresqlOptions);
   const core::system::Options& environment() const;
   const std::vector<std::string>& args() const;

 private:
   core::system::Options environment_;
   std::vector<std::string> args_;
};

} // namespace db
} // namespace server
} // namespace rstudio
