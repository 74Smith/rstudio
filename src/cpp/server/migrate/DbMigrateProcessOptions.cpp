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

#include <server/ServerPaths.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <server_core/ServerDatabase.hpp>

#include "DbMigrateProcessOptions.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace db {

Error DbMigrateProcessOptions::configure(
      const std::string logFilePath,
      const SqliteConnectionOptions& sqliteOptions,
      const PostgresqlConnectionOptions& postgresqlOptions)
{
   log::forwardLogOptionsEnvVars(&environment_);

   args_.push_back("--source");
   args_.push_back(sqliteOptions.file);

   args_.push_back("--logfile");
   args_.push_back(logFilePath);

   if (!postgresqlOptions.connectionUri.empty())
   {
      auto connectionUri = postgresqlOptions.connectionUri;
      if (!postgresqlOptions.password.empty())
      {
         // check to see if connection uri doesn't have a password (ex.
         // postgresql://username@host:port/database). If it doesn't, add it
         boost::regex re("(postgres|postgresql)://([^/#?]+)(.*)",
                         boost::regex::icase);
         boost::smatch matches;
         std::string host;
         if (boost::regex_match(connectionUri, matches, re))
         {
            host = matches[2];
         }
         std::vector<std::string> hostParts;
         boost::split(hostParts, host, boost::is_any_of("@"));
         if (hostParts.size() == 2)
         {
            std::vector<std::string> userParts;
            boost::split(userParts, hostParts[0], boost::is_any_of(":"));
            if (userParts.size() == 1)
            {
               boost::replace_first(connectionUri,
                                    hostParts[0],
                                    hostParts[0] + ":" +
                                        postgresqlOptions.password);
            }
         }
      }

      environment_.push_back(
          std::make_pair(kDbMigrateDbUriEnvVar, connectionUri));
   }
   else
   {
      if (!postgresqlOptions.host.empty())
      {
         args_.push_back("--host");
         args_.push_back(postgresqlOptions.host);
      }
      if (!postgresqlOptions.port.empty())
      {
         args_.push_back("--port");
         args_.push_back(postgresqlOptions.port);
      }
      if (!postgresqlOptions.database.empty())
      {
         args_.push_back("--db");
         args_.push_back(postgresqlOptions.database);
      }
      if (!postgresqlOptions.username.empty())
      {
         args_.push_back("--user");
         args_.push_back(postgresqlOptions.username);
      }
      if (!postgresqlOptions.password.empty())
         environment_.push_back(std::make_pair(kDbMigrateDbPasswordEnvVar,
                                              postgresqlOptions.password));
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

} // namespace db
} // namespace server
} // namespace rstudio
