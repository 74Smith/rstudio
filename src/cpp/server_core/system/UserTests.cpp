/*
 * UserTests.cpp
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

#include <server_core/system/User.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/system/User.hpp>

#include <iostream>

using namespace rstudio::core;

namespace rstudio {
namespace server_core {
namespace system {
namespace user {
namespace tests {

namespace {
void cleanupUser(const Error& creationError, uid_t uid, gid_t gid)
{
   if (creationError)
      return;

   Error error = deleteUser(uid);
   if (error)
   {
      std::cerr << "Error deleting user: " << error.getMessage() << std::endl;
   }
   error = deleteGroup(gid);
   if (error)
   {
      std::cerr << "Error deleting group: " << error.getMessage() << std::endl;
   }
}
} // anonymous namespace

TEST_CASE("Creating Users")
{
   Error userCreationError;
   test_that("We can create a user")
   {
      userCreationError = createUser("testuser", 10000, 10000, "/home/testuser", "/bin/bash");
      REQUIRE_FALSE(userCreationError);

      core::system::User user;
      Error error = core::system::User::getUserFromIdentifier("testuser", user);
      expect_false(error);

      expect_true(user.exists());
      expect_equal(user.getUserId(), 10000);
      expect_equal(user.getGroupId(), 10000);
      expect_equal(user.getShell(), "/bin/bash");
      expect_equal(user.getUsername(), "testuser");
      expect_equal(user.getRealName(), "testuser");

      // Note: home direcotries are not created by the createUser function
      FilePath homePath("/home/testuser");
      expect_equal(user.getHomePath(), homePath);
      expect_false(homePath.exists());
   }
   cleanupUser(userCreationError, 10000, 10000);

   userCreationError = Success();
   test_that("We fail to create a user that already exists")
   {
      userCreationError = createUser("testuser", 10000, 10000, "/home/testuser", "/bin/bash");
      REQUIRE_FALSE(userCreationError);

      core::system::User user;
      Error error = core::system::User::getUserFromIdentifier("testuser", user);
      expect_false(error);
      expect_true(user.exists()); 
      
      error = createUser("testuser", 10000, 10000, "/home/testuser", "/bin/bash");
      expect_true(error);

      // Delete the user
      error = deleteUser(10000);
      REQUIRE_FALSE(error);
      error = deleteGroup(10000);
      REQUIRE_FALSE(error);
   }
   cleanupUser(userCreationError, 10000, 10000);
} 

} // namespace tests
} // namespace user
} // namespace system
} // namespace server_core
} // namespace rstudio
