/*
 * DatabaseUtilsOverlay.cpp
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

#include <server_core/DatabaseUtilsOverlay.hpp>

#include <core/Database.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/Environment.hpp>

#include <shared_core/Error.hpp>

#include <core/Database.hpp>
#include <shared_core/Error.hpp>

namespace rstudio {
namespace server_core {
namespace database {
namespace utils {
namespace overlay {

using namespace core;
using namespace core::database;

Error readPostgresqlOptions(PostgresqlConnectionOptions& options)
{
   // Allow using environment variables for the Postgres password.
   const std::string passwordEnv = system::getenv("WORKBENCH_POSTGRES_PASSWORD");
   const std::string passwordFileEnv = system::getenv("WORKBENCH_POSTGRES_PASSWORD_FILE");
   if (!passwordFileEnv.empty() && !passwordEnv.empty())
   {
      LOG_WARNING_MESSAGE("Both WORKBENCH_POSTGRES_PASSWORD and "
                           "WORKBENCH_POSTGRES_PASSWORD_FILE are set. The "
                           "former will take precedence.");
   }

   if (!passwordEnv.empty())
   {
      options.password = passwordEnv;
   }
   else if (!passwordFileEnv.empty())
   {
      Error error = readStringFromFile(FilePath(passwordFileEnv), &options.password);
      if (error)
      {
         error.addProperty("description",
                           "Failed to read Postgres database password file "
                           "set via WORKBENCH_POSTGRES_PASSWORD_FILE");
         return error;
      }
   }

   return Success();
}

} // namespace overlay
} // namespace utils
} // namespace database
} // namespace server_core
} // namespace rstudio
