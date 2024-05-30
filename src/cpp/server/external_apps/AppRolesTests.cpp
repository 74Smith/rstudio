/*
 * AppRolesTests.cpp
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


#include <tests/TestThat.hpp>

#include <boost/filesystem.hpp>


#include "../ServerDatabaseTests.hpp"

#include "AppRoles.hpp"



using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace rstudio::server::test;
using namespace boost::posix_time;

namespace rstudio {
namespace server {
namespace external_apps {

namespace {

const std::string kUsername1 = "user1@posit.co";
const std::string kPosixName1 = "user1";
const std::string kUsername2 = "user2@posit.co";
const std::string kPosixName2 = "user2";

boost::shared_ptr<IConnection> getDatabaseConnection()
{
   static boost::filesystem::path tempPath =
       boost::filesystem::temp_directory_path();
   static FilePath dbPath =
       FilePath(boost::filesystem::canonical(tempPath).string())
           .completeChildPath("external-app-tests.sqlite");
   static boost::shared_ptr<IConnection> connection =
       initializeSQLiteDatabase(dbPath);
   return connection;
}

bool roleExists(const std::string& username, const Role& role)
{
   auto connection = getDatabaseConnection();
   // need to join licensed_users and external_app_roles tables
   int exists;
   Query query = connection
                     ->query("SELECT COUNT(*) FROM external_app_roles WHERE "
                             "user_id = (SELECT id FROM licensed_users WHERE "
                             "(user_name = :un OR posix_name = :pn)) AND "
                             "app_name = :an AND role_name = :rn AND "
                             "instance_identifier = :id AND is_default = :df")
                     .withInput(username)
                     .withInput(username)
                     .withInput(role.appName)
                     .withInput(role.name)
                     .withInput(role.instanceId)
                     .withInput(role.isDefault ? 1 : 0)
                     .withOutput(exists);
   Error error = connection->execute(query);
   expect_false(error);
   return exists;
}

int numRoles(const std::string& username)
{
   auto connection = getDatabaseConnection();
   int count;
   Query query = connection
                     ->query("SELECT COUNT(*) FROM external_app_roles WHERE "
                             "user_id = (SELECT id FROM licensed_users WHERE "
                             "(user_name = :un OR posix_name = :pn))")
                     .withInput(username)
                     .withInput(username)
                     .withOutput(count);
   Error error = connection->execute(query);
   expect_false(error);
   return count;
}

void cleanupDb()
{
   auto connection = getDatabaseConnection();
   connection->executeStr(
       "DELETE FROM licensed_users; DELETE FROM external_app_roles;");
}

void testUsers()
{
   const auto queryString =
       "INSERT INTO licensed_users (user_name, posix_name, last_sign_in) "
       "VALUES (:un, :pn, '2023-02-14T19:10:20.030951Z')";
   auto connection = getDatabaseConnection();
   Query query = connection->query(queryString)
                     .withInput(kUsername1)
                     .withInput(kPosixName1);
   Error error = connection->execute(query);
   expect_false(error);
   query = connection->query(queryString)
               .withInput(kUsername2)
               .withInput(kPosixName2);
   error = connection->execute(query);
   expect_false(error);
}
} // anonymous namespace

test_context("AppRoles")
{

   test_that("Can add role for a user")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role("app1", "role1", "instance1");
      expect_false(roleExists(kUsername1, role));
      expect_true(numRoles(kUsername1) == 0);
      Error error = store.addRole(kUsername1, role);
      expect_false(error);

      expect_true(roleExists(kUsername1, role));
   }

   test_that("Can remove role for a user")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role("app1", "role1", "instance1");
      expect_false(roleExists(kUsername1, role));
      expect_true(numRoles(kUsername1) == 0);
      Error error = store.addRole(kUsername1, role);
      expect_false(error);
      expect_true(roleExists(kUsername1, role));

      error = store.removeRole(kUsername1, role);
      expect_false(error);
      expect_false(roleExists(kUsername1, role));
   }

   test_that("Can add multiple roles for a user")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role1("app1", "role1", "instance1");
      const Role role2("app1", "role2", "instance2");
      expect_false(roleExists(kUsername1, role1));
      expect_false(roleExists(kUsername1, role2));
      expect_true(numRoles(kUsername1) == 0);
      Error error = store.addRole(kUsername1, role1);
      expect_false(error);
      error = store.addRole(kUsername1, role2);
      expect_false(error);

      expect_true(roleExists(kUsername1, role1));
      expect_true(roleExists(kUsername1, role2));
      expect_true(numRoles(kUsername1) == 2);
   }

   test_that("Can add the same role for different instances")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role1("app1", "role1", "instance1");
      const Role role2("app1", "role1", "instance2");
      expect_false(roleExists(kUsername1, role1));
      expect_false(roleExists(kUsername1, role2));
      Error error = store.addRole(kUsername1, role1);
      expect_false(error);
      error = store.addRole(kUsername1, role2);
      expect_false(error);

      expect_true(roleExists(kUsername1, role1));
      expect_true(roleExists(kUsername1, role2));
      expect_true(numRoles(kUsername1) == 2);
   }

   test_that("Can add the same role for different apps")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role1("app1", "role1", "instance1");
      const Role role2("app2", "role1", "instance1");
      expect_false(roleExists(kUsername1, role1));
      expect_false(roleExists(kUsername1, role2));
      Error error = store.addRole(kUsername1, role1);
      expect_false(error);
      error = store.addRole(kUsername1, role2);
      expect_false(error);

      expect_true(roleExists(kUsername1, role1));
      expect_true(roleExists(kUsername1, role2));
      expect_true(numRoles(kUsername1) == 2);
   }

   test_that("Can add the same role for different users")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role1("app1", "role1", "instance1");
      const Role role2("app1", "role1", "instance1");
      expect_false(roleExists(kUsername1, role1));
      expect_false(roleExists(kUsername2, role2));
      Error error = store.addRole(kUsername1, role1);
      expect_false(error);
      error = store.addRole(kUsername2, role2);
      expect_false(error);

      expect_true(roleExists(kUsername1, role1));
      expect_true(roleExists(kUsername2, role2));
      expect_true(numRoles(kUsername1) == 1);
      expect_true(numRoles(kUsername2) == 1);
   }

   test_that("Can get roles for a user")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role1("app1", "role1", "instance1");
      const Role role2("app1", "role2", "instance2");
      expect_false(roleExists(kUsername1, role1));
      expect_false(roleExists(kUsername1, role2));
      Error error = store.addRole(kUsername1, role1);
      expect_false(error);
      error = store.addRole(kUsername1, role2);
      expect_false(error);

      auto result = store.getRoles(kUsername1);
      expect_true(result);
      auto roles = result.value();
      expect_true(roles.size() == 2);
      expect_true(std::find(roles.begin(), roles.end(), role1) != roles.end());
      expect_true(std::find(roles.begin(), roles.end(), role2) != roles.end());
   }

   test_that("Can get roles for a user with posix name")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role1("app1", "role1", "instance1");
      const Role role2("app1", "role2", "instance2");
      expect_false(roleExists(kPosixName1, role1));
      expect_false(roleExists(kPosixName1, role2));
      Error error = store.addRole(kUsername1, role1);
      expect_false(error);
      error = store.addRole(kUsername1, role2);
      expect_false(error);

      auto result = store.getRoles(kPosixName1);
      expect_true(result);
      auto roles = result.value();
      expect_true(roles.size() == 2);
      expect_true(std::find(roles.begin(), roles.end(), role1) != roles.end());
      expect_true(std::find(roles.begin(), roles.end(), role2) != roles.end());
   }

   test_that("Can get roles for a specific app")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role1("app1", "role1", "instance1");
      const Role role2("app2", "role2", "instance2");
      expect_false(roleExists(kUsername1, role1));
      expect_false(roleExists(kUsername1, role2));
      Error error = store.addRole(kUsername1, role1);
      expect_false(error);
      error = store.addRole(kUsername1, role2);
      expect_false(error);

      auto result = store.getRoles(kUsername1, "app1");
      expect_true(result);
      auto roles = result.value();
      expect_true(roles.size() == 1);
      expect_true(std::find(roles.begin(), roles.end(), role1) != roles.end());
   }

   test_that("Can get roles for a specific instance")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role1("app1", "role1", "instance1");
      const Role role2("app1", "role2", "instance2");
      expect_false(roleExists(kUsername1, role1));
      expect_false(roleExists(kUsername1, role2));
      Error error = store.addRole(kUsername1, role1);
      expect_false(error);
      error = store.addRole(kUsername1, role2);
      expect_false(error);

      auto result = store.getRoles(kUsername1, "app1", "instance1");
      expect_true(result);
      auto roles = result.value();
      expect_true(roles.size() == 1);
      expect_true(std::find(roles.begin(), roles.end(), role1) != roles.end());
   }

   test_that("Get roles returns empty list when user has no roles")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      auto result = store.getRoles(kUsername1);
      expect_true(result);
      auto roles = result.value();
      expect_true(roles.empty());
   }

   test_that("addRole fails when user does not exist")
   {
      cleanupDb();
      AppRolesStore store(getDatabaseConnection);
      const Role role("app1", "role1", "instance1");
      Error error = store.addRole(kUsername1, role);
      expect_true(error);
      expect_true(error.getCode() == boost::system::errc::invalid_argument);
   }

   test_that("removeRole fails when user does not exist")
   {
      cleanupDb();
      AppRolesStore store(getDatabaseConnection);
      const Role role("app1", "role1", "instance1");
      Error error = store.removeRole(kUsername1, role);
      expect_true(error);
      expect_true(error.getCode() == boost::system::errc::invalid_argument);
   }

   test_that("removeRole succeeds even if role does not exist")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role("app1", "role1", "instance1");
      expect_false(roleExists(kUsername1, role));
      Error error = store.removeRole(kUsername1, role);
      expect_false(error);
   }

   test_that("getRoles fails when user does not exist")
   {
      cleanupDb();
      AppRolesStore store(getDatabaseConnection);
      auto result = store.getRoles(kUsername1);
      expect_false(result);
      expect_true(result.error().getCode() ==
                  boost::system::errc::invalid_argument);
   }

   test_that("Can update existing role for a user")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role("app1", "role1", "instance1");
      expect_false(roleExists(kUsername1, role));
      expect_true(numRoles(kUsername1) == 0);
      Error error = store.addRole(kUsername1, role);
      expect_false(error);
      expect_true(roleExists(kUsername1, role));

      const Role updatedRole("app1", "role1", "instance1", true);
      error = store.addRole(kUsername1, updatedRole);
      expect_false(error);
      expect_false(roleExists(kUsername1, role));
      expect_true(roleExists(kUsername1, updatedRole));
      expect_true(numRoles(kUsername1) == 1);
   }

   test_that("Can set roles with setinstanceRoles")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role1("app1", "role1", "instance1");
      const Role role2("app1", "role2", "instance1");
      expect_false(roleExists(kUsername1, role1));
      expect_false(roleExists(kUsername1, role2));
      expect_true(numRoles(kUsername1) == 0);
      Error error = store.setInstanceRoles(
          kUsername1, "app1", "instance1", {"role1", "role2"});
      expect_false(error);

      expect_true(roleExists(kUsername1, role1));
      expect_true(roleExists(kUsername1, role2));
      expect_true(numRoles(kUsername1) == 2);
   }

   test_that("setinstanceRoles removes roles not in the list")
   {
      cleanupDb();
      testUsers();
      AppRolesStore store(getDatabaseConnection);
      const Role role1("app1", "role1", "instance1");
      const Role role2("app1", "role2", "instance2");
      expect_false(roleExists(kUsername1, role1));
      expect_false(roleExists(kUsername1, role2));
      expect_true(numRoles(kUsername1) == 0);
      Error error = store.addRole(kUsername1, role1);
      expect_false(error);
      error = store.addRole(kUsername1, role2);
      expect_false(error);
      expect_true(numRoles(kUsername1) == 2);

      error = store.setInstanceRoles(
          kUsername1, "app1", "instance1", {"role2", "role3"});
      expect_false(error);

      expect_false(roleExists(kUsername1, role1));
      expect_true(roleExists(kUsername1, {"app1", "role2", "instance1"}));
      expect_true(roleExists(kUsername1, {"app1", "role3", "instance1"}));
      expect_true(roleExists(kUsername1, role2));
      expect_true(numRoles(kUsername1) == 3);
   }

   test_that("Error on null database connection")
   {
      AppRolesStore store([]() -> database::DatabaseConnection
                          { return nullptr; });
      const Role role("app1", "role1", "instance1");
      Error error = store.addRole(kUsername1, role);
      expect_true(error);
      expect_true(error.getCode() ==
                  boost::system::errc::resource_unavailable_try_again);

      error = store.removeRole(kUsername1, role);
      expect_true(error);
      expect_true(error.getCode() ==
                  boost::system::errc::resource_unavailable_try_again);

      auto result = store.getRoles(kUsername1);
      expect_false(result);
      expect_true(result.error().getCode() ==
                  boost::system::errc::resource_unavailable_try_again);
   }
}

} // namespace external_app_roles
} // namespace server
} // namespace rstudio
