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

#include <core/system/PosixGroup.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/system/User.hpp>

#include <iostream>

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace server_core {
namespace system {
namespace user {
namespace tests {


// Forward declare these
core::Error deleteUser(uint32_t uid);
core::Error deleteGroup(uint32_t gid);

namespace {

void cleanupGroup(const Error& creationError, gid_t gid)
{
   if (creationError)
      return;

   Error error = deleteGroup(gid);
   if (error)
   {
      std::cerr << "Error deleting group: " << error.getMessage() << std::endl;
   }
}

void cleanupUser(const Error& creationError, uid_t uid, gid_t gid)
{
   if (creationError)
      return;

   Error error = deleteUser(uid);
   if (error)
   {
      std::cerr << "Error deleting user: " << error.getMessage() << std::endl;
   }
   
   cleanupGroup(creationError, gid);
}

}// anonymous namespace

TEST_CASE("Creating Users")
{
   Error userCreationError;
   test_that("We can create a user")
   {
      userCreationError = createUser("testuser", 10000, 10000, "/home/testuser", "/bin/bash");
      REQUIRE_FALSE(userCreationError);

      User user;
      Error error = User::getUserFromIdentifier("testuser", user);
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

   test_that("We fail to create a user that already exists")
   {
      userCreationError = createUser("testuser", 10000, 10000, "/home/testuser", "/bin/bash");
      REQUIRE_FALSE(userCreationError);

      User user;
      Error error = User::getUserFromIdentifier("testuser", user);
      expect_false(error);
      expect_true(user.exists()); 
      
      error = createUser("testuser", 10000, 10000, "/home/testuser", "/bin/bash");
      expect_true(error);
   }
   cleanupUser(userCreationError, 10000, 10000);

   test_that("We can override a user that already exists")
   {
      userCreationError = createUser("testuser", 10000, 10000, "/home/testuser", "/bin/bash");
      REQUIRE_FALSE(userCreationError);

      User userBefore;
      Error error = User::getUserFromIdentifier("testuser", userBefore);
      expect_false(error);

      expect_true(userBefore.exists());
      expect_equal(userBefore.getUserId(), 10000);
      expect_equal(userBefore.getGroupId(), 10000);
      expect_equal(userBefore.getShell(), "/bin/bash");
      expect_equal(userBefore.getUsername(), "testuser");
      expect_equal(userBefore.getRealName(), "testuser");

      // Note: home direcotries are not created by the createUser function
      FilePath homePathBefore("/home/testuser");
      expect_equal(userBefore.getHomePath(), homePathBefore);
      expect_false(homePathBefore.exists());
      
      error = createUser("testuser", 10000, 10000, "/mnt/home/testuser", "/bin/zsh", true);
      expect_false(error);

      core::system::User userAfter;
      error = core::system::User::getUserFromIdentifier("testuser", userAfter);
      expect_true(userAfter.exists());
      expect_equal(userAfter.getUserId(), 10000);
      expect_equal(userAfter.getGroupId(), 10000);
      expect_equal(userAfter.getShell(), "/bin/zsh");
      expect_equal(userAfter.getUsername(), "testuser");
      expect_equal(userAfter.getRealName(), "testuser");

      // Note: home direcotries are not created by the createUser function
      FilePath homePathAfter("/mnt/home/testuser");
      expect_equal(userAfter.getHomePath(), homePathAfter);
      expect_false(homePathAfter.exists());
   }
   cleanupUser(userCreationError, 10000, 10000);
}

TEST_CASE("Creating Groups")
{
   Error groupCreationError;
   test_that("We can create a group")
   {
      groupCreationError = createGroup("testgroup", 10000);
      REQUIRE_FALSE(groupCreationError);

      group::Group group;
      Error error = group::groupFromId(10000, &group);
      expect_false(error);

      expect_equal(group.groupId, 10000);
      expect_equal(group.name, "testgroup");
      expect_true(group.members.empty());
   }
   cleanupGroup(groupCreationError, 10000);

   test_that("We fail to create a group that already exists")
   {
      groupCreationError = createGroup("testgroup", 10000);
      REQUIRE_FALSE(groupCreationError);

      group::Group group;
      Error error = group::groupFromName("testgroup", &group);
      expect_false(error);
      
      expect_equal(group.groupId, 10000);
      expect_equal(group.name, "testgroup");
      expect_true(group.members.empty());

      error = createGroup("testgroup", 10000);
      expect_true(error);
   }
   cleanupGroup(groupCreationError, 10000);
}

TEST_CASE("Adding Users to Groups")
{
   Error userCreationError, groupCreationError;
   test_that("We can add a user to a group")
   {
      groupCreationError = createGroup("testgroup", 12002);
      REQUIRE_FALSE(groupCreationError);

      userCreationError = createUser("testuser", 10000, 10000, "/home/testuser", "/bin/bash");
      REQUIRE_FALSE(groupCreationError);

      User user;
      Error error = User::getUserFromIdentifier("testuser", user);
      expect_false(error);
      expect_true(user.exists());
      expect_equal(user.getUserId(), 10000);
      expect_equal(user.getGroupId(), 10000);

      // Check that the user only has its own group to start
      std::vector<GidType> groupIdsBefore = group::userGroupIds(user);
      expect_true(groupIdsBefore.size() == 1);
      expect_true(groupIdsBefore[0] == 10000);

      // Add the user to the test group
      error = addUserToGroup("testuser", 12002);
      expect_false(error);

      // Check that the user is in both groups now. Clear the cache first to ensure we're not getting stale data.
      group::removeUserFromGroupCache(user.getUsername());
      std::vector<GidType> groupIdsAfter = group::userGroupIds(user);
      expect_true(groupIdsAfter.size() == 2);
      expect_true(std::find(groupIdsAfter.begin(), groupIdsAfter.end(), 10000) != groupIdsAfter.end());
      expect_true(std::find(groupIdsAfter.begin(), groupIdsAfter.end(), 12002) != groupIdsAfter.end());
   }
   cleanupUser(userCreationError, 10000, 10000);
   cleanupGroup(groupCreationError, 12002);
}

} // namespace tests
} // namespace user
} // namespace system
} // namespace server_core
} // namespace rstudio
