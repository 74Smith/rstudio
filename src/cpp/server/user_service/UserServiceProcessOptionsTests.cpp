/*
 * UserServiceProcessOptionsTests.cpp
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

#include <tests/TestThat.hpp>

#include <core/Database.hpp>

#include <server/ServerPaths.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/auth/ServerAuthHandlerOverlay.hpp>

#include "UserServiceProcessOptions.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace user_service {

const Result<std::string> nssUserToken = "user-token";
const Result<std::string> nssRootToken = "root-token";

test_context("User Service Process Options Tests")
{
   test_that("Base environment is configured correctly")
   {
      database::SqliteConnectionOptions sqliteOptions;
      sqliteOptions.file = "/tmp/test.db";
      UserServiceProcessOptions options;

      options.configure(sqliteOptions, nssUserToken, nssRootToken);
      const auto& env = options.environment();

      std::pair<std::string, std::string> expectedPair =
          std::make_pair(kUserServiceSocketPathEnvVar,
                         serverTmpDir()
                             .completeChildPath(kUserServiceSocket)
                             .getAbsolutePath());
      expect_true(std::find(env.begin(), env.end(), expectedPair) != env.end());

      expectedPair =
          std::make_pair(kUserServiceHomeDirRootEnvVar,
                         getServerStringOption(kUserProvisioningHomeDirRoot));
      expect_true(std::find(env.begin(), env.end(), expectedPair) != env.end());

      expectedPair = std::make_pair(
          kNamedUserLimitEnvVar,
          std::to_string(auth::handler::overlay::getNamedUserLimit()));
      expect_true(std::find(env.begin(), env.end(), expectedPair) != env.end());

      expectedPair =
          std::make_pair(kStartUidEnvVar, std::to_string(minStartUid));
      expect_true(std::find(env.begin(), env.end(), expectedPair) != env.end());

      expectedPair = std::make_pair(kUserServiceRequestKeyEnvVar,
                                    userServiceRequestKey().value());
      expect_true(std::find(env.begin(), env.end(), expectedPair) != env.end());

      expectedPair =
          std::make_pair(kUserServiceNssRootTokenEnvVar, nssRootToken.value());
      expect_true(std::find(env.begin(), env.end(), expectedPair) != env.end());

      expectedPair =
          std::make_pair(kUserServiceNssUserTokenEnvVar, nssUserToken.value());
      expect_true(std::find(env.begin(), env.end(), expectedPair) != env.end());
   }

   test_that("Invalid NSS user token")
   {
      UserServiceProcessOptions options;
      const Result<std::string> invalidToken =
          Unexpected(systemError(boost::system::errc::invalid_argument,
                                 ERROR_LOCATION));
      const auto error = options.configure(
          database::SqliteConnectionOptions(), invalidToken, nssRootToken);
      expect_true(error);
   }

   test_that("Invalid NSS root token")
   {
      UserServiceProcessOptions options;
      const Result<std::string> invalidToken =
          Unexpected(systemError(boost::system::errc::invalid_argument,
                                 ERROR_LOCATION));
      const auto error = options.configure(
          database::SqliteConnectionOptions(), nssUserToken, invalidToken);
      expect_true(error);
   }

   test_that("Sqlite Database options")
   {
      database::SqliteConnectionOptions sqliteOptions;
      sqliteOptions.file = "/tmp/test.db";
      UserServiceProcessOptions options;
      options.configure(sqliteOptions, nssUserToken, nssRootToken);
      const auto& args = options.args();
      expect_true(args[0] == "serve");
      auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
      expect_true(providerIt != args.end());
      expect_true(*(providerIt + 1) == "sqlite");
      auto fileIt = std::find(args.begin(), args.end(), "--db-file");
      expect_true(fileIt != args.end());
      expect_true(*(fileIt + 1) == sqliteOptions.file);
   }

   test_that("Postgresql Database uri")
   {
      database::PostgresqlConnectionOptions postgresqlOptions;
      postgresqlOptions.connectionUri = "postgresql://user:pass@host:port/db";
      UserServiceProcessOptions options;
      options.configure(postgresqlOptions, nssUserToken, nssRootToken);
      const auto& args = options.args();
      expect_true(args[0] == "serve");
      auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
      expect_true(providerIt != args.end());
      expect_true(*(providerIt + 1) == "postgresql");
      const auto& env = options.environment();
      std::pair<std::string, std::string> expectedPair = std::make_pair(
          kUserServiceDbUriEnvVar, postgresqlOptions.connectionUri);
      expect_true(std::find(env.begin(), env.end(), expectedPair) != env.end());
   }

   test_that("Postgresql Database uri with separate password")
   {
      database::PostgresqlConnectionOptions postgresqlOptions;
      postgresqlOptions.connectionUri = "postgresql://user@host:port/db";
      postgresqlOptions.password = "pass";
      UserServiceProcessOptions options;
      options.configure(postgresqlOptions, nssUserToken, nssRootToken);
      const auto& args = options.args();
      expect_true(args[0] == "serve");
      auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
      expect_true(providerIt != args.end());
      expect_true(*(providerIt + 1) == "postgresql");
      const auto& env = options.environment();
      std::pair<std::string, std::string> expectedPair = std::make_pair(
          kUserServiceDbUriEnvVar, "postgresql://user:pass@host:port/db");
      expect_true(std::find(env.begin(), env.end(), expectedPair) != env.end());
   }

   test_that("Postgresql Database uri with no password")
   {
      database::PostgresqlConnectionOptions postgresqlOptions;
      postgresqlOptions.connectionUri = "postgresql://user@host:port/db";
      UserServiceProcessOptions options;
      options.configure(postgresqlOptions, nssUserToken, nssRootToken);
      const auto& args = options.args();
      expect_true(args[0] == "serve");
      auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
      expect_true(providerIt != args.end());
      expect_true(*(providerIt + 1) == "postgresql");
      const auto& env = options.environment();
      std::pair<std::string, std::string> expectedPair = std::make_pair(
          kUserServiceDbUriEnvVar, "postgresql://user@host:port/db");
      expect_true(std::find(env.begin(), env.end(), expectedPair) != env.end());
   }

   test_that("Postgresql Database uri with no userspec")
   {
      database::PostgresqlConnectionOptions postgresqlOptions;
      postgresqlOptions.connectionUri = "postgresql://host:port/db";
      postgresqlOptions.password = "pass";
      UserServiceProcessOptions options;
      options.configure(postgresqlOptions, nssUserToken, nssRootToken);
      const auto& args = options.args();
      expect_true(args[0] == "serve");
      auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
      expect_true(providerIt != args.end());
      expect_true(*(providerIt + 1) == "postgresql");
      const auto& env = options.environment();
      std::pair<std::string, std::string> expectedPair = std::make_pair(
          kUserServiceDbUriEnvVar, "postgresql://host:port/db");
      expect_true(std::find(env.begin(), env.end(), expectedPair) != env.end());
   }

   test_that("Postgresql Database uri with parameter list")
   {
      database::PostgresqlConnectionOptions postgresqlOptions;
      postgresqlOptions.connectionUri =
          "postgresql://user@host:port/db?param1=value1&param2=value2";
      postgresqlOptions.password = "pass";
      UserServiceProcessOptions options;
      options.configure(postgresqlOptions, nssUserToken, nssRootToken);
      const auto& args = options.args();
      expect_true(args[0] == "serve");
      auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
      expect_true(providerIt != args.end());
      expect_true(*(providerIt + 1) == "postgresql");
      const auto& env = options.environment();
      std::pair<std::string, std::string> expectedPair = std::make_pair(
          kUserServiceDbUriEnvVar,
          "postgresql://user:pass@host:port/db?param1=value1&param2=value2");
      expect_true(std::find(env.begin(), env.end(), expectedPair) != env.end());
   }

   test_that("Postgresql Database options")
   {
      database::PostgresqlConnectionOptions postgresqlOptions;
      postgresqlOptions.host = "localhost";
      postgresqlOptions.port = "5432";
      postgresqlOptions.database = "rstudio";
      postgresqlOptions.username = "user";
      postgresqlOptions.password = "pass";
      UserServiceProcessOptions options;
      options.configure(postgresqlOptions, nssUserToken, nssRootToken);
      const auto& args = options.args();
      expect_true(args[0] == "serve");
      auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
      expect_true(providerIt != args.end());
      expect_true(*(providerIt + 1) == "postgresql");
      auto hostIt = std::find(args.begin(), args.end(), "--db-host");
      expect_true(hostIt != args.end());
      expect_true(*(hostIt + 1) == postgresqlOptions.host);
      auto portIt = std::find(args.begin(), args.end(), "--db-port");
      expect_true(portIt != args.end());
      expect_true(*(portIt + 1) == postgresqlOptions.port);
      auto dbIt = std::find(args.begin(), args.end(), "--db-database");
      expect_true(dbIt != args.end());
      expect_true(*(dbIt + 1) == postgresqlOptions.database);
      auto userIt = std::find(args.begin(), args.end(), "--db-username");
      expect_true(userIt != args.end());
      expect_true(*(userIt + 1) == postgresqlOptions.username);
      const auto& env = options.environment();
      std::pair<std::string, std::string> expectedPair = std::make_pair(
          kUserServiceDbPasswordEnvVar, postgresqlOptions.password);
      expect_true(std::find(env.begin(), env.end(), expectedPair) != env.end());
   }
}

} // namespace user_service
} // namespace server
} // namespace rstudio
