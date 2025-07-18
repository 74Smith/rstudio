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

#include "../migrate/DbMigrateProcessOptions.hpp"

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

   if (getServerBoolOption(kUserProvisioningMkHomeDir))
   {
      environment_.push_back(std::make_pair(kMkHomeDirEnvVar, "1"));
   }

   auto namedUserLimit = auth::handler::overlay::getNamedUserLimit();
   environment_.push_back(std::make_pair(kNamedUserLimitEnvVar, std::to_string(namedUserLimit)));

   int startUid = getServerIntOption(kUserProvisioningStartUid, minStartUid);
   environment_.push_back(std::make_pair(kStartUidEnvVar, std::to_string(startUid)));

   int startGid = getServerIntOption(kGroupProvisioningStartGid, minStartGid);
   environment_.push_back(std::make_pair(kStartGidEnvVar, std::to_string(startGid)));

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

   const database::Driver driver =
       server_core::database::getConfiguredDriver(databaseOptions);

   const auto result = db::configureProcessDbOptions(databaseOptions, driver, args_, environment_);
   if (!result)
      return result.error();

   const auto dbPassword = result.value();
   if (!dbPassword.empty())
   {
      const auto paddingResult = db::padPostgresPassword(dbPassword);
      if (!paddingResult)
         return paddingResult.error();

      postgresPassword_ = paddingResult.value();
      args_.push_back("--db-password");
      args_.push_back("stdin");
   }

   if (driver == database::Driver::Sqlite)
   {
      args_.push_back("--db-provider");
      args_.push_back("sqlite");
   }
   else if (driver == database::Driver::Postgresql)
   {
      args_.push_back("--db-provider");
      args_.push_back("postgresql");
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

const std::string& UserServiceProcessOptions::postgresPassword() const
{
   return postgresPassword_;
}

} // namespace user_service
} // namespace server
} // namespace rstudio
