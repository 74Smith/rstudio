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

#include <gtest/gtest.h>

#include <core/Database.hpp>
#include <core/system/Environment.hpp>
#include <core/Result.hpp>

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

class UserServiceProcessOptionsTest : public ::testing::Test
{
protected:
   void SetUp() override
   {
      // Setup SQLite options
      sqliteOptions_.file = "/tmp/test.db";
   }
   
   // Common test data
   database::SqliteConnectionOptions sqliteOptions_;
};

TEST_F(UserServiceProcessOptionsTest, BaseEnvironmentIsConfiguredCorrectly)
{
   database::SqliteConnectionOptions sqliteOptions;
   sqliteOptions.file = "/tmp/test.db";
   UserServiceProcessOptions options;

   const auto error = options.configure(sqliteOptions, nssUserToken, nssRootToken);
   EXPECT_FALSE(error);
   EXPECT_TRUE(options.postgresPassword().empty());
   
   const auto& env = options.environment();

   std::pair<std::string, std::string> expectedPair =
       std::make_pair(kUserServiceSocketPathEnvVar,
                      serverTmpDir()
                          .completeChildPath(kUserServiceSocket)
                          .getAbsolutePath());
   EXPECT_TRUE(std::find(env.begin(), env.end(), expectedPair) != env.end());

   expectedPair =
       std::make_pair(kUserServiceHomeDirRootEnvVar,
                      getServerStringOption(kUserProvisioningHomeDirRoot));
   EXPECT_TRUE(std::find(env.begin(), env.end(), expectedPair) != env.end());

   expectedPair = std::make_pair(
       kNamedUserLimitEnvVar,
       std::to_string(auth::handler::overlay::getNamedUserLimit()));
   EXPECT_TRUE(std::find(env.begin(), env.end(), expectedPair) != env.end());

   expectedPair =
       std::make_pair(kStartUidEnvVar, std::to_string(minStartUid));
   EXPECT_TRUE(std::find(env.begin(), env.end(), expectedPair) != env.end());

   expectedPair =
       std::make_pair(kStartGidEnvVar, std::to_string(minStartGid));
   EXPECT_TRUE(std::find(env.begin(), env.end(), expectedPair) != env.end());

   expectedPair = std::make_pair(kUserServiceRequestKeyEnvVar,
                                 userServiceRequestKey().value());
   EXPECT_TRUE(std::find(env.begin(), env.end(), expectedPair) != env.end());

   expectedPair =
       std::make_pair(kUserServiceNssRootTokenEnvVar, nssRootToken.value());
   EXPECT_TRUE(std::find(env.begin(), env.end(), expectedPair) != env.end());

   expectedPair =
       std::make_pair(kUserServiceNssUserTokenEnvVar, nssUserToken.value());
   EXPECT_TRUE(std::find(env.begin(), env.end(), expectedPair) != env.end());
}

TEST_F(UserServiceProcessOptionsTest, InvalidNssUserToken)
{
   UserServiceProcessOptions options;
   const Result<std::string> invalidToken = Unexpected(systemError(boost::system::errc::invalid_argument, ERROR_LOCATION));
   const auto error = options.configure(
       database::SqliteConnectionOptions(), invalidToken, nssRootToken);
   EXPECT_TRUE(error);
}

TEST_F(UserServiceProcessOptionsTest, InvalidNssRootToken)
{
   UserServiceProcessOptions options;
   const Result<std::string> invalidToken = Unexpected(systemError(boost::system::errc::invalid_argument, ERROR_LOCATION));
   const auto error = options.configure(
       database::SqliteConnectionOptions(), nssUserToken, invalidToken);
   EXPECT_TRUE(error);
}

TEST_F(UserServiceProcessOptionsTest, SqliteDatabaseOptions)
{
   database::SqliteConnectionOptions sqliteOptions;
   sqliteOptions.file = "/tmp/test.db";
   UserServiceProcessOptions options;
   const auto error = options.configure(sqliteOptions, nssUserToken, nssRootToken);
   EXPECT_FALSE(error);
   EXPECT_TRUE(options.postgresPassword().empty());
   
   const auto& args = options.args();
   EXPECT_EQ(args[0], "serve");
   
   auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
   EXPECT_TRUE(providerIt != args.end());
   EXPECT_EQ(*(providerIt + 1), "sqlite");
   
   auto fileIt = std::find(args.begin(), args.end(), "--sqlite-file");
   EXPECT_TRUE(fileIt != args.end());
   EXPECT_EQ(*(fileIt + 1), sqliteOptions.file);
}

TEST_F(UserServiceProcessOptionsTest, PostgresqlDatabaseUri)
{
   database::PostgresqlConnectionOptions postgresqlOptions;
   postgresqlOptions.connectionUri = "postgresql://user:pass@host:port/db";
   UserServiceProcessOptions options;
   const auto error = options.configure(postgresqlOptions, nssUserToken, nssRootToken);
   EXPECT_FALSE(error);
   EXPECT_EQ(options.postgresPassword().substr(200), "pass");
   
   const auto& args = options.args();
   EXPECT_EQ(args[0], "serve");
   
   auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
   EXPECT_TRUE(providerIt != args.end());
   EXPECT_EQ(*(providerIt + 1), "postgresql");
   
   auto dbPasswordIt = std::find(args.begin(), args.end(), "--db-password");
   EXPECT_EQ(*(dbPasswordIt + 1), "stdin");
   EXPECT_TRUE(dbPasswordIt != args.end());

   const auto& env = options.environment();
   auto connStrIt = std::find_if(
       env.begin(), env.end(),
       [](const std::pair<std::string, std::string>& pair) {
          return pair.first == db::kUserServiceDbConnStrEnvVar;
       });
   EXPECT_TRUE(connStrIt != env.end());
   EXPECT_TRUE(boost::contains(connStrIt->second, "host='host'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "port='port'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "dbname='db'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "user='user'"));
   EXPECT_FALSE(boost::contains(connStrIt->second, "password='pass'"));
}

TEST_F(UserServiceProcessOptionsTest, PostgresqlDatabaseUriWithSeparatePassword)
{
   database::PostgresqlConnectionOptions postgresqlOptions;
   postgresqlOptions.connectionUri = "postgresql://user@host:port/db";
   postgresqlOptions.password = "pass";
   UserServiceProcessOptions options;
   const auto error = options.configure(postgresqlOptions, nssUserToken, nssRootToken);
   EXPECT_FALSE(error);
   EXPECT_EQ(options.postgresPassword().substr(200), "pass");
   
   const auto& args = options.args();
   EXPECT_EQ(args[0], "serve");
   
   auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
   EXPECT_TRUE(providerIt != args.end());
   EXPECT_EQ(*(providerIt + 1), "postgresql");
   
   auto dbPasswordIt = std::find(args.begin(), args.end(), "--db-password");
   EXPECT_EQ(*(dbPasswordIt + 1), "stdin");
   EXPECT_TRUE(dbPasswordIt != args.end());
   
   const auto& env = options.environment();
   auto connStrIt = std::find_if(
       env.begin(), env.end(),
       [](const std::pair<std::string, std::string>& pair) {
          return pair.first == db::kUserServiceDbConnStrEnvVar;
       });
   EXPECT_TRUE(connStrIt != env.end());
   EXPECT_TRUE(boost::contains(connStrIt->second, "host='host'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "port='port'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "dbname='db'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "user='user'"));
   EXPECT_FALSE(boost::contains(connStrIt->second, "password='pass'"));
}

TEST_F(UserServiceProcessOptionsTest, PostgresqlDatabaseUriWithNoPassword)
{
   database::PostgresqlConnectionOptions postgresqlOptions;
   postgresqlOptions.connectionUri = "postgresql://user@host:port/db?sslkey=key&sslcert=cert&sslrootcert=root";
   UserServiceProcessOptions options;
   const auto error = options.configure(postgresqlOptions, nssUserToken, nssRootToken);
   EXPECT_FALSE(error);
   EXPECT_TRUE(options.postgresPassword().empty());
   
   const auto& args = options.args();
   EXPECT_EQ(args[0], "serve");
   
   auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
   EXPECT_TRUE(providerIt != args.end());
   EXPECT_EQ(*(providerIt + 1), "postgresql");
   
   const auto& env = options.environment();
   auto dbPasswordIt = std::find(args.begin(), args.end(), "--db-password");
   EXPECT_TRUE(dbPasswordIt == args.end());
   
   auto connStrIt = std::find_if(
       env.begin(), env.end(),
       [](const std::pair<std::string, std::string>& pair) {
          return pair.first == db::kUserServiceDbConnStrEnvVar;
       });
   EXPECT_TRUE(connStrIt != env.end());
   EXPECT_TRUE(boost::contains(connStrIt->second, "host='host'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "port='port'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "dbname='db'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "user='user'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "sslkey='key'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "sslcert='cert'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "sslrootcert='root'"));
   EXPECT_FALSE(boost::contains(connStrIt->second, "password='pass'"));
}

TEST_F(UserServiceProcessOptionsTest, PostgresqlDatabaseUriWithNoUserspec)
{
   database::PostgresqlConnectionOptions postgresqlOptions;
   postgresqlOptions.connectionUri = "postgresql://host:port/db";
   postgresqlOptions.password = "pass";
   UserServiceProcessOptions options;
   const auto error = options.configure(postgresqlOptions, nssUserToken, nssRootToken);
   EXPECT_FALSE(error);
   EXPECT_EQ(options.postgresPassword().substr(200), "pass");
   
   const auto& args = options.args();
   EXPECT_EQ(args[0], "serve");
   
   auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
   EXPECT_TRUE(providerIt != args.end());
   EXPECT_EQ(*(providerIt + 1), "postgresql");
   
   auto dbPasswordIt = std::find(args.begin(), args.end(), "--db-password");
   EXPECT_EQ(*(dbPasswordIt + 1), "stdin");
   EXPECT_TRUE(dbPasswordIt != args.end());
   
   const auto& env = options.environment();
   auto connStrIt = std::find_if(
       env.begin(), env.end(),
       [](const std::pair<std::string, std::string>& pair) {
          return pair.first == db::kUserServiceDbConnStrEnvVar;
       });
   EXPECT_TRUE(connStrIt != env.end());
   EXPECT_TRUE(boost::contains(connStrIt->second, "host='host'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "port='port'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "dbname='db'"));
   EXPECT_FALSE(boost::contains(connStrIt->second, "password='pass'"));
}

TEST_F(UserServiceProcessOptionsTest, PostgresqlDatabaseOptions)
{
   database::PostgresqlConnectionOptions postgresqlOptions;
   postgresqlOptions.host = "postgres";
   postgresqlOptions.port = "1234";
   postgresqlOptions.database = "testdb";
   postgresqlOptions.username = "testuser";
   postgresqlOptions.password = "pass";
   UserServiceProcessOptions options;
   const auto error = options.configure(postgresqlOptions, nssUserToken, nssRootToken);
   EXPECT_FALSE(error);
   EXPECT_EQ(options.postgresPassword().substr(200), "pass");
   
   const auto& args = options.args();
   EXPECT_EQ(args[0], "serve");
   
   auto providerIt = std::find(args.begin(), args.end(), "--db-provider");
   EXPECT_TRUE(providerIt != args.end());
   EXPECT_EQ(*(providerIt + 1), "postgresql");
   
   const auto& env = options.environment();
   auto dbPasswordIt = std::find(args.begin(), args.end(), "--db-password");
   EXPECT_EQ(*(dbPasswordIt + 1), "stdin");
   EXPECT_TRUE(dbPasswordIt != args.end());

   auto connStrIt = std::find_if(
       env.begin(), env.end(),
       [](const std::pair<std::string, std::string>& pair) {
          return pair.first == db::kUserServiceDbConnStrEnvVar;
       });
   EXPECT_TRUE(connStrIt != env.end());
   EXPECT_TRUE(boost::contains(connStrIt->second, "host='postgres'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "port='1234'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "dbname='testdb'"));
   EXPECT_TRUE(boost::contains(connStrIt->second, "user='testuser'"));
   EXPECT_FALSE(boost::contains(connStrIt->second, "password='pass'"));
}

} // namespace user_service
} // namespace server
} // namespace rstudio