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
namespace core {
namespace system {
namespace group {
namespace tests {

void clearGroupCache();
} // namespace tests
} // namespace group
} // namespace system
} // namespace core
} // namespace rstudio

namespace rstudio {
namespace server_core {
namespace system {
namespace user {
namespace tests {



TEST_CASE("Creating Users")
{
   test_that("We can create a user")
   {
      Error error = createUser("testuser", 10000, 10000, "/home/testuser", "/bin/bash");
      REQUIRE_FALSE(error);

      User user;
      error = User::getUserFromIdentifier("testuser", user);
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

      // For some reason, the user is not in the group, even though the user
      // has this group as its primary group. This matches how users are created
      // with useradd.
      group::Group group;
      error = group::groupFromId(10000, &group);
      expect_false(error);
      expect_equal(group.name, "testuser");
      expect_true(group.members.empty());
   }

   test_that("We fail to create a user that already exists")
   {
      User user;
      Error error = User::getUserFromIdentifier("testuser", user);
      expect_false(error);
      expect_true(user.exists()); 
      
      error = createUser("testuser", 10000, 10000, "/home/testuser", "/bin/bash");
      expect_true(error);
   }
}

TEST_CASE("Creating Groups")
{
   test_that("We can create a group")
   {
      Error error = createGroup("testgroup", 12002);
      REQUIRE_FALSE(error);

      group::Group group;
      error = group::groupFromId(12002, &group);
      expect_false(error);

      expect_equal(group.groupId, 12002);
      expect_equal(group.name, "testgroup");
      expect_true(group.members.empty());
   }

   test_that("We fail to create a group that already exists")
   {
      group::Group group;
      Error error = group::groupFromName("testgroup", &group);
      expect_false(error);
      
      expect_equal(group.groupId, 12002);
      expect_equal(group.name, "testgroup");
      expect_true(group.members.empty());

      error = createGroup("testgroup", 12002);
      expect_true(error);
   }
}

TEST_CASE("Adding Users to Groups")
{
   test_that("We can add a user to a group")
   {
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

      rstudio::core::system::group::tests::clearGroupCache();
      group::Group testGroup;
      error = group::groupFromId(12002, &testGroup);
      expect_false(error);
      expect_true(testGroup.members.size() == 1);
      if (testGroup.members.size() == 1)
         expect_true(testGroup.members[0] == "testuser");
   }
}

} // namespace tests
} // namespace user
} // namespace system
} // namespace server_core
} // namespace rstudio
