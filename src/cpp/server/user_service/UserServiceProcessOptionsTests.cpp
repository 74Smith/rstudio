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
#include "../migrate/DbMigrateProcessOptions.hpp"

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

      const auto error = options.configure(sqliteOptions, nssUserToken, nssRootToken);
      expect_false(error);
      expect_true(options.postgresPassword().empty());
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

      expectedPair =
          std::make_pair(kStartGidEnvVar, std::to_string(minStartGid));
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
      const auto error = options.configure(sqliteOptions, nssUserToken, nssRootToken);
      expect_false(error);
      expect_true(options.postgresPassword().empty());
      const auto& args = options.args();
      expect_true(args[0] == "serve");
      auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
      expect_true(providerIt != args.end());
      expect_true(*(providerIt + 1) == "sqlite");
      auto fileIt = std::find(args.begin(), args.end(), "--sqlite-file");
      expect_true(fileIt != args.end());
      expect_true(*(fileIt + 1) == sqliteOptions.file);
   }

   test_that("Postgresql Database uri")
   {
      database::PostgresqlConnectionOptions postgresqlOptions;
      postgresqlOptions.connectionUri = "postgresql://user:pass@host:port/db";
      UserServiceProcessOptions options;
      const auto error = options.configure(postgresqlOptions, nssUserToken, nssRootToken);
      expect_false(error);
      expect_true(options.postgresPassword().substr(200) == "pass");
      const auto& args = options.args();
      expect_true(args[0] == "serve");
      auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
      expect_true(providerIt != args.end());
      expect_true(*(providerIt + 1) == "postgresql");
      auto dbPasswordIt = std::find(args.begin(), args.end(), "--db-password");
      expect_true(*(dbPasswordIt + 1) == "stdin");
      expect_true(dbPasswordIt != args.end());

      const auto& env = options.environment();
      auto connStrIt = std::find_if(
          env.begin(), env.end(),
          [](const std::pair<std::string, std::string>& pair) {
             return pair.first == db::kUserServiceDbConnStrEnvVar;
          });
      expect_true(connStrIt != env.end());
      expect_true(boost::contains(connStrIt->second, "host='host'"));
      expect_true(boost::contains(connStrIt->second, "port='port'"));
      expect_true(boost::contains(connStrIt->second, "dbname='db'"));
      expect_true(boost::contains(connStrIt->second, "user='user'"));
      expect_false(boost::contains(connStrIt->second, "password='pass'"));

   }

   test_that("Postgresql Database uri with separate password")
   {
      database::PostgresqlConnectionOptions postgresqlOptions;
      postgresqlOptions.connectionUri = "postgresql://user@host:port/db";
      postgresqlOptions.password = "pass";
      UserServiceProcessOptions options;
      const auto error = options.configure(postgresqlOptions, nssUserToken, nssRootToken);
      expect_false(error);
      expect_true(options.postgresPassword().substr(200) == "pass");
      const auto& args = options.args();
      expect_true(args[0] == "serve");
      auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
      expect_true(providerIt != args.end());
      expect_true(*(providerIt + 1) == "postgresql");
      auto dbPasswordIt = std::find(args.begin(), args.end(), "--db-password");
      expect_true(*(dbPasswordIt + 1) == "stdin");
      expect_true(dbPasswordIt != args.end());
      const auto& env = options.environment();
      auto connStrIt = std::find_if(
          env.begin(), env.end(),
          [](const std::pair<std::string, std::string>& pair) {
             return pair.first == db::kUserServiceDbConnStrEnvVar;
          });
      expect_true(connStrIt != env.end());
      expect_true(boost::contains(connStrIt->second, "host='host'"));
      expect_true(boost::contains(connStrIt->second, "port='port'"));
      expect_true(boost::contains(connStrIt->second, "dbname='db'"));
      expect_true(boost::contains(connStrIt->second, "user='user'"));
      expect_false(boost::contains(connStrIt->second, "password='pass'"));
   }

   test_that("Postgresql Database uri with no password")
   {
      database::PostgresqlConnectionOptions postgresqlOptions;
      postgresqlOptions.connectionUri = "postgresql://user@host:port/db?sslkey=key&sslcert=cert&sslrootcert=root";
      UserServiceProcessOptions options;
      const auto error = options.configure(postgresqlOptions, nssUserToken, nssRootToken);
      expect_false(error);
      expect_true(options.postgresPassword().empty());
      const auto& args = options.args();
      expect_true(args[0] == "serve");
      auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
      expect_true(providerIt != args.end());
      expect_true(*(providerIt + 1) == "postgresql");
      const auto& env = options.environment();
      auto dbPasswordIt = std::find(args.begin(), args.end(), "--db-password");
      expect_true(dbPasswordIt == args.end());
      auto connStrIt = std::find_if(
          env.begin(), env.end(),
          [](const std::pair<std::string, std::string>& pair) {
             return pair.first == db::kUserServiceDbConnStrEnvVar;
          });
      expect_true(connStrIt != env.end());
      expect_true(boost::contains(connStrIt->second, "host='host'"));
      expect_true(boost::contains(connStrIt->second, "port='port'"));
      expect_true(boost::contains(connStrIt->second, "dbname='db'"));
      expect_true(boost::contains(connStrIt->second, "user='user'"));
      expect_true(boost::contains(connStrIt->second, "sslkey='key'"));
      expect_true(boost::contains(connStrIt->second, "sslcert='cert'"));
      expect_true(boost::contains(connStrIt->second, "sslrootcert='root'"));
      expect_false(boost::contains(connStrIt->second, "password='pass'"));
   }

   test_that("Postgresql Database uri with no userspec")
   {
      database::PostgresqlConnectionOptions postgresqlOptions;
      postgresqlOptions.connectionUri = "postgresql://host:port/db";
      postgresqlOptions.password = "pass";
      UserServiceProcessOptions options;
      const auto error = options.configure(postgresqlOptions, nssUserToken, nssRootToken);
      expect_false(error);
      expect_true(options.postgresPassword().substr(200) == "pass");
      const auto& args = options.args();
      expect_true(args[0] == "serve");
      auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
      expect_true(providerIt != args.end());
      expect_true(*(providerIt + 1) == "postgresql");
      auto dbPasswordIt = std::find(args.begin(), args.end(), "--db-password");
      expect_true(*(dbPasswordIt + 1) == "stdin");
      expect_true(dbPasswordIt != args.end());
      const auto& env = options.environment();
      auto connStrIt = std::find_if(
          env.begin(), env.end(),
          [](const std::pair<std::string, std::string>& pair) {
             return pair.first == db::kUserServiceDbConnStrEnvVar;
          });
      expect_true(connStrIt != env.end());
      expect_true(boost::contains(connStrIt->second, "host='host'"));
      expect_true(boost::contains(connStrIt->second, "port='port'"));
      expect_true(boost::contains(connStrIt->second, "dbname='db'"));
      expect_false(boost::contains(connStrIt->second, "password='pass'"));
   }

   test_that("Postgresql Database options")
   {
      database::PostgresqlConnectionOptions postgresqlOptions;
      postgresqlOptions.host = "postgres";
      postgresqlOptions.port = "1234";
      postgresqlOptions.database = "testdb";
      postgresqlOptions.username = "testuser";
      postgresqlOptions.password = "pass";
      UserServiceProcessOptions options;
      const auto error = options.configure(postgresqlOptions, nssUserToken, nssRootToken);
      expect_false(error);
      expect_true(options.postgresPassword().substr(200) == "pass");
      const auto& args = options.args();
      expect_true(args[0] == "serve");
      auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
      expect_true(providerIt != args.end());
      expect_true(*(providerIt + 1) == "postgresql");
      const auto& env = options.environment();
      auto dbPasswordIt = std::find(args.begin(), args.end(), "--db-password");
      expect_true(*(dbPasswordIt + 1) == "stdin");
      expect_true(dbPasswordIt != args.end());

      auto connStrIt = std::find_if(
          env.begin(), env.end(),
          [](const std::pair<std::string, std::string>& pair) {
             return pair.first == db::kUserServiceDbConnStrEnvVar;
          });
      expect_true(connStrIt != env.end());
      expect_true(boost::contains(connStrIt->second, "host='postgres'"));
      expect_true(boost::contains(connStrIt->second, "port='1234'"));
      expect_true(boost::contains(connStrIt->second, "dbname='testdb'"));
      expect_true(boost::contains(connStrIt->second, "user='testuser'"));
      expect_false(boost::contains(connStrIt->second, "password='pass'"));
   }
}

} // namespace user_service
} // namespace server
} // namespace rstudio
