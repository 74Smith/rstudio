/*
 * UserServiceProcessOptions.cpp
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

#include "UserServiceProcessOptions.hpp"

#include <core/LogOptions.hpp>
#include <core/system/Crypto.hpp>

#include <server_core/ServerDatabase.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPaths.hpp>
#include <server/auth/ServerAuthHandlerOverlay.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace user_service {

namespace {

Result<std::string> generateKey() {
   std::vector<unsigned char> key;
   Error error = core::system::crypto::random(32, key);
   if (error)
      return Unexpected(error);
   
   std::string keyStr;
   error = core::system::crypto::base64Encode(key.data(), key.size(), keyStr);
   if (error)
      return Unexpected(error);
   return keyStr;
}

} // anonymous namespace

Result<std::string> userServiceRequestKey()
{
   static const auto keyResult = generateKey();
   return keyResult;
}

Error UserServiceProcessOptions::configure(
    const database::ConnectionOptions& databaseOptions,
    Result<std::string> nssUserToken,
    Result<std::string> nssRootToken)
{
   log::forwardLogOptionsEnvVars(&environment_);

   environment_.push_back(std::make_pair(
       kUserServiceSocketPathEnvVar,
       serverTmpDir().completeChildPath(kUserServiceSocket).getAbsolutePath()));

   const auto homeDirRoot = getServerStringOption(kUserProvisioningHomeDirRoot);
   environment_.push_back(
       std::make_pair(kUserServiceHomeDirRootEnvVar, homeDirRoot));

   auto namedUserLimit = auth::handler::overlay::getNamedUserLimit();
   environment_.push_back(std::make_pair(kNamedUserLimitEnvVar, std::to_string(namedUserLimit)));

   int startUid = getServerIntOption(kUserProvisioningStartUid, minStartUid);
   environment_.push_back(std::make_pair(kStartUidEnvVar, std::to_string(startUid)));

   if (getServerBoolOption(kUserServiceProfiling))
   {
      environment_.push_back({kUserServiceEnableProfilingEnvVar, "1"});
   }
   
   const auto requestKeyResult = userServiceRequestKey();
   if (requestKeyResult)
   {
      environment_.push_back(
          std::make_pair(kUserServiceRequestKeyEnvVar, requestKeyResult.value()));
   }
   else
   {
      return requestKeyResult.error();
   }

   if (nssUserToken)
   {
      environment_.push_back(
          std::make_pair(kUserServiceNssUserTokenEnvVar, nssUserToken.value()));
   }
   else
   {
      return nssUserToken.error();
   }

   if (nssRootToken)
   {
      environment_.push_back(
          std::make_pair(kUserServiceNssRootTokenEnvVar, nssRootToken.value()));
   }
   else
   {
      return nssRootToken.error();
   }

   args_.push_back("serve");

   database::Driver driver =
       server_core::database::getConfiguredDriver(databaseOptions);

   if (driver == database::Driver::Sqlite)
   {
      const auto sqliteOptions =
          boost::get<database::SqliteConnectionOptions>(databaseOptions);
      args_.push_back("--db-provider");
      args_.push_back("sqlite");
      args_.push_back("--db-file");
      args_.push_back(sqliteOptions.file);
   }
   else if (driver == database::Driver::Postgresql)
   {
      const auto postgresqlOptions =
          boost::get<database::PostgresqlConnectionOptions>(databaseOptions);
      args_.push_back("--db-provider");
      args_.push_back("postgresql");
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
                  //              postgres[ql]           username
                  connectionUri = matches[1] + "://" + hostParts[0] + ":" +
                  //                                          hostname:port  /databasename
                            postgresqlOptions.password + "@" + hostParts[1] + matches[3];
               }
            }
         }

         environment_.push_back(
             std::make_pair(kUserServiceDbUriEnvVar, connectionUri));
      }
      else
      {
         if (!postgresqlOptions.host.empty())
         {
            args_.push_back("--db-host");
            args_.push_back(postgresqlOptions.host);
         }
         if (!postgresqlOptions.port.empty())
         {
            args_.push_back("--db-port");
            args_.push_back(postgresqlOptions.port);
         }
         if (!postgresqlOptions.database.empty())
         {
            args_.push_back("--db-database");
            args_.push_back(postgresqlOptions.database);
         }
         if (!postgresqlOptions.username.empty())
         {
            args_.push_back("--db-username");
            args_.push_back(postgresqlOptions.username);
         }
         if (!postgresqlOptions.password.empty())
            environment_.push_back(std::make_pair(kUserServiceDbPasswordEnvVar,
                                                  postgresqlOptions.password));
      }
   }
   else
   {
      return systemError(boost::system::errc::not_supported,
                         "Unable to configure user service options, "
                         "unsupported database driver.",
                         ERROR_LOCATION);
   }

   return Success();
}

const core::system::Options& UserServiceProcessOptions::environment() const
{
   return environment_;
}

const std::vector<std::string>& UserServiceProcessOptions::args() const
{
   return args_;
}

} // namespace user_service
} // namespace server
} // namespace rstudio
