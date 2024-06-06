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

#include <boost/date_time/posix_time/posix_time.hpp>
#include <boost/thread.hpp>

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

namespace {
template<typename T>
bool contains(std::vector<T>& collection, const T& value)
{
   return std::find(collection.begin(), collection.end(), value) != collection.end();
}
} // anonymous namespace

// NOTE: When adding new tests here that require Docker, please add the [requiresDocker] tag to the test case.
// Other projects (Launcher) also run the server_core unit tests, and they don't do the Docker build step.

// User and Group tests not supported on MacOS
#ifndef __APPLE__

TEST_CASE("Creating Users", "[requiresDocker]")
{
   test_that("We can create a user")
   {
      Error error = createUser("testuser", 10000, 10000, "/home/testuser", "/bin/bash");
      expect_false(error);

      boost::this_thread::sleep(boost::posix_time::milliseconds(500));

      User user;
      error = User::getUserFromIdentifier("testuser", user);
      expect_false(error);

      expect_true(user.exists());
      expect_equal(user.getUserId(), 10000);
      expect_equal(user.getGroupId(), 10000);
      expect_equal(user.getShell(), "/bin/bash");
      expect_equal(user.getUsername(), "testuser");
      expect_equal(user.getRealName(), "testuser");

      // Note: home directories are not created by the createUser function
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

   test_that("We can create a user with less standard values") 
   {
      Error error = createUser("testuser2", 10001, 10010, "/mnt/home/tu2", "/bin/zsh");
      expect_false(error);

      boost::this_thread::sleep(boost::posix_time::milliseconds(500));

      User user;
      error = User::getUserFromIdentifier("testuser2", user);
      expect_false(error);

      expect_true(user.exists());
      expect_equal(user.getUserId(), 10001);
      expect_equal(user.getGroupId(), 10010);
      expect_equal(user.getShell(), "/bin/zsh");
      expect_equal(user.getUsername(), "testuser2");
      expect_equal(user.getRealName(), "testuser2");

      // Note: home direcotries are not created by the createUser function
      FilePath homePath("/mnt/home/tu2");
      expect_equal(user.getHomePath(), homePath);
      expect_false(homePath.exists());

      // For some reason, the user is not in the group, even though the user
      // has this group as its primary group. This matches how users are created
      // with useradd.
      group::Group group;
      error = group::groupFromId(10010, &group);
      expect_false(error);
      expect_equal(group.name, "testuser2");
      expect_true(group.members.empty());
   }

   test_that("We can create a user with an email address as a username")
   {
      Error error = createUser("testuser3@posit.co", 10003, 10003, "/home/testuser3@posit.co", "/bin/sh");
      expect_false(error);

      boost::this_thread::sleep(boost::posix_time::milliseconds(500));

      User user;
      error = User::getUserFromIdentifier("testuser3@posit.co", user);
      expect_false(error);

      expect_true(user.exists());
      expect_equal(user.getUserId(), 10003);
      expect_equal(user.getGroupId(), 10003);
      expect_equal(user.getShell(), "/bin/sh");
      expect_equal(user.getUsername(), "testuser3@posit.co");
      expect_equal(user.getRealName(), "testuser3@posit.co");

      // Note: home direcotries are not created by the createUser function
      FilePath homePath("/home/testuser3@posit.co");
      expect_equal(user.getHomePath(), homePath);
      expect_false(homePath.exists());

      // For some reason, the user is not in the group, even though the user
      // has this group as its primary group. This matches how users are created
      // with useradd.
      group::Group group;
      error = group::groupFromId(10003, &group);
      expect_false(error);
      expect_equal(group.name, "testuser3@posit.co");
      expect_true(group.members.empty());
   }

   test_that("We fail to create a user that already exists with a different uid")
   {
      User user;
      Error error = User::getUserFromIdentifier("testuser", user);
      expect_false(error);
      expect_true(user.exists());

      error = createUser("testuser", 10066, 10000, "/home/testuser", "/bin/bash");
      expect_true(error);
   }

   test_that("We can create a user that already exists with the same uid")
   {
      User user;
      Error error = User::getUserFromIdentifier("testuser", user);
      expect_false(error);
      expect_true(user.exists()); 
      
      error = createUser("testuser", user.getUserId(), user.getGroupId(), "/home/testuser", "/bin/bash");
      expect_false(error);
   }

   test_that("We can create a user that already exists with the same uid and get warnings about the homedir and shell not matching")
   {
      User user;
      Error error = User::getUserFromIdentifier("testuser", user);
      expect_false(error);
      expect_true(user.exists());

      error = createUser("testuser", user.getUserId(), user.getGroupId(), "/home/ignoredtestuser", "/bin/ignoredshell");
      expect_false(error);
   }
}

TEST_CASE("Creating Groups", "[requiresDocker]")
{
   test_that("We can create a group")
   {
      Error error = createGroup("testgroup", 12002);
      expect_false(error);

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

TEST_CASE("Adding Users to Groups", "[requiresDocker]")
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
      expect_true(contains<GidType>(groupIdsBefore, 10000));

      // Add the user to the test group
      error = addUserToGroup("testuser", 12002);
      expect_false(error);

      // Check that the user is in both groups now. Clear the cache first to ensure we're not getting stale data.
      group::removeUserFromGroupCache(user.getUsername());
      std::vector<GidType> groupIdsAfter = group::userGroupIds(user);
      expect_true(groupIdsAfter.size() == 2);
      expect_true(contains<GidType>(groupIdsAfter, 10000));
      expect_true(contains<GidType>(groupIdsAfter, 12002));

      rstudio::core::system::group::tests::clearGroupCache();
      group::Group testGroup;
      error = group::groupFromId(12002, &testGroup);
      expect_false(error);
      expect_true(testGroup.members.size() == 1);
      if (testGroup.members.size() == 1)
         expect_true(testGroup.members[0] == "testuser");
   }

   test_that("We can't add a user to a group that doesn't exist")
   {
      User user;
      Error error = User::getUserFromIdentifier("testuser", user);
      expect_false(error);

      group::Group group;
      error = group::groupFromId(12003, &group);
      expect_true(error);

      error = addUserToGroup("testuser", 12003);
      expect_true(error);
   }

   test_that("We can add a user to a group mutliple times correctly")
   {

      User user;
      Error error = User::getUserFromIdentifier("testuser", user);
      expect_false(error);
      expect_true(user.exists());
      expect_equal(user.getUserId(), 10000);
      expect_equal(user.getGroupId(), 10000);

      // Check that the user is in the group to start
      std::vector<GidType> groupIdsBefore = group::userGroupIds(user);
      expect_true(groupIdsBefore.size() == 2);
      expect_true(contains<GidType>(groupIdsBefore, 10000));
      expect_true(contains<GidType>(groupIdsBefore, 12002));

      // Add the user to the test group
      error = addUserToGroup("testuser", 12002);
      expect_false(error);

      // Check that the user is in both groups now. Clear the cache first to ensure we're not getting stale data.
      group::removeUserFromGroupCache(user.getUsername());
      std::vector<GidType> groupIdsAfter = group::userGroupIds(user);
      expect_true(groupIdsAfter.size() == 2);
      expect_true(contains<GidType>(groupIdsAfter, 10000));
      expect_true(contains<GidType>(groupIdsAfter, 12002));

      rstudio::core::system::group::tests::clearGroupCache();
      group::Group testGroup;
      error = group::groupFromId(12002, &testGroup);
      expect_false(error);
      expect_true(testGroup.members.size() == 1);
      if (testGroup.members.size() == 1)
         expect_true(testGroup.members[0] == "testuser");
   }

   test_that("We can add a second and third user to a group")
   {
      User user1;
      Error error = User::getUserFromIdentifier("testuser", user1);
      expect_false(error);

      User user2;
      error = User::getUserFromIdentifier("testuser2", user2);
      expect_false(error);

      User user3;
      error = User::getUserFromIdentifier("testuser3@posit.co", user3);
      expect_false(error);

      // To start with the group should only have one member
      rstudio::core::system::group::tests::clearGroupCache();
      group::Group testGroupBefore;
      error = group::groupFromId(12002, &testGroupBefore);
      expect_false(error);
      expect_true(testGroupBefore.members.size() == 1);
      expect_true(contains(testGroupBefore.members, user1.getUsername()));

      // Add the second user to the group
      error = addUserToGroup("testuser2", 12002);
      expect_false(error);

      // The group should now have two members
      rstudio::core::system::group::tests::clearGroupCache();
      group::Group testGroupMiddle;
      error = group::groupFromId(12002, &testGroupMiddle);
      expect_false(error);
      expect_true(testGroupMiddle.members.size() == 2);
      expect_true(contains(testGroupMiddle.members, user1.getUsername()));
      expect_true(contains(testGroupMiddle.members, user2.getUsername()));

      // Add the third user to the group
      error = addUserToGroup("testuser3@posit.co", 12002);
      expect_false(error);

      // The group should now have three members
      rstudio::core::system::group::tests::clearGroupCache();
      group::Group testGroupAfter;
      error = group::groupFromId(12002, &testGroupAfter);
      expect_false(error);
      expect_true(testGroupAfter.members.size() == 3);
      expect_true(contains(testGroupAfter.members, user1.getUsername()));
      expect_true(contains(testGroupAfter.members, user2.getUsername()));
      expect_true(contains(testGroupAfter.members, user3.getUsername()));
   }
}

#endif //!__APPLE__

} // namespace tests
} // namespace user
} // namespace system
} // namespace server_core
} // namespace rstudio
