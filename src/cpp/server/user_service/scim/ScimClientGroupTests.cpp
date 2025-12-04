/*
 * ScimClientGroupTests.cpp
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

#include "ScimClientTestFixture.hpp"

namespace rstudio {
namespace server {
namespace user_service {

class GroupFixture : public ScimClientTestFixture
{
protected:
   MockTransaction* expectUserExists()
   {
      auto* tx = new MockTransaction();
      http::Request req;
      expectedGetUserRequest(req, "testuser@test.com");
      http::Response resp;
      resp.setBody(responseBodyUserExists);
      resp.setStatusCode(http::status::Ok);
      tx->when(req).thenReturn(resp);
      requestSequence.expect(tx);
      return tx;
   }
};


TEST_F(GroupFixture, AddUserWhenGroupMissing)
{
   // First request - check if user exists
   expectUserExists();
   
   // Second request - check if group exists
   expectGroupLookup("testgroup", emptyGroupResponseBody);
   
   // Third request - create group with member
   auto* createGroupTx = new MockTransaction();
   http::Request req;
   expectedCreateGroupRequest(req, "testgroup", "2");
   http::Response resp;
   resp.setBody(groupCreatedResponseBody);
   resp.setStatusCode(http::status::Created);
   createGroupTx->when(req).thenReturn(resp);
   requestSequence.expect(createGroupTx);
   
   Result<ScimUser> result = client->ensureUser("testuser@test.com", {"testgroup"});
   ASSERT_TRUE(result);
}


TEST_F(GroupFixture, EnsureUserAddsUserToExistingGroup)
{
   // First request - check if user exists
   expectUserExists();
   
   // Second request - check if group exists
   expectGroupLookup("testgroup", groupExistsResponseBody);
   
   // Third request - add member to group
   expectAddToGroupOperation("3", "2");
   
   Result<ScimUser> result = client->ensureUser("testuser@test.com", {"testgroup"});
   ASSERT_TRUE(result);
}


TEST_F(GroupFixture, EnsureUserSucceedsWhenUserIsAlreadyInGroup)
{
   // First request - check if user exists
   expectUserExists();
   
   // Second request - check if group exists with user already a member
   auto* tx = new MockTransaction();
   http::Request req;
   expectedGetGroupRequest(req, "testgroup");
   http::Response resp;
   resp.setBody(groupWithUserResponseBody);
   resp.setStatusCode(http::status::Ok);
   tx->when(req).thenReturn(resp);
   requestSequence.expect(tx);
   
   Result<ScimUser> result = client->ensureUser("testuser@test.com", {"testgroup"});
   ASSERT_TRUE(result);
}


TEST_F(GroupFixture, EnsureUserReturnsErrorWhenGroupSearchReturnsMultipleGroups)
{
   // First request - check if user exists
   expectUserExists();
   
   // Second request - group search returns multiple groups
   expectGroupLookup("testgroup", multipleGroupsResponseBody);
   
   Result<ScimUser> result = client->ensureUser("testuser@test.com", {"testgroup"});
   ASSERT_FALSE(result);
   ASSERT_EQ(result.error().getCode(), static_cast<int>(errc::TooManyUsersFoundError));
}


TEST_F(GroupFixture, EnsureUserReturnsErrorWhenGroupSearchRequestFails)
{
   // First request - check if user exists
   expectUserExists();
   
   // Second request - group search fails
   expectGroupLookup("testgroup", "", http::status::InternalServerError);
   
   Result<ScimUser> result = client->ensureUser("testuser@test.com", {"testgroup"});
   ASSERT_FALSE(result);
   ASSERT_EQ(result.error().getCode(), static_cast<int>(errc::UserServiceError));
}

} // namespace user_service
} // namespace server
} // namespace rstudio