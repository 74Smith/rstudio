/*
 * ScimClientUserTests.cpp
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

class UserFixture : public ScimClientTestFixture
{
};

// Lock user operations tests


TEST_F(UserFixture, LockUser)
{
   expectUserLookup("testuser", responseBody);
   expectLockOperation("4", true);
   
   Error error = client->lockUser("testuser");
   ASSERT_FALSE(error);
}


TEST_F(UserFixture, LockUserEmptyResult)
{
   expectUserLookup("testuser", emptyResponseBody);
   
   Error error = client->lockUser("testuser");
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserNotFoundError));
}


TEST_F(UserFixture, LockUserMultipleResults)
{
   expectUserLookup("testuser", multipleResponseBody);
   
   Error error = client->lockUser("testuser");
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::TooManyUsersFoundError));
}


TEST_F(UserFixture, LockUserWrongUsername)
{
   expectUserLookup("testuser", responseBodyIncorrectUsername);
   
   Error error = client->lockUser("testuser");
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserMismatchError));
}


TEST_F(UserFixture, LockUserShouldFailWithHttpErrorOnGet)
{
   expectUserLookup("testuser", "", http::status::InternalServerError);
   
   Error error = client->lockUser("testuser");
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserServiceError));
}


TEST_F(UserFixture, LockUserShouldFailWithHttpErrorOnPatch)
{
   expectUserLookup("testuser", responseBody);
   
   auto* patchTx = new MockTransaction();
   http::Request req;
   expectedLockPatchRequest(req, "4", true);
   http::Response resp;
   resp.setStatusCode(http::status::InternalServerError);
   patchTx->when(req).thenReturn(resp);
   requestSequence.expect(patchTx);
   
   Error error = client->lockUser("testuser");
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserServiceError));
}


TEST_F(UserFixture, LockUserShouldSucceedWithNoContent)
{
   expectUserLookup("testuser", responseBody);
   
   auto* patchTx = new MockTransaction();
   http::Request req;
   expectedLockPatchRequest(req, "4", true);
   http::Response resp;
   resp.setStatusCode(http::status::NoContent);
   patchTx->when(req).thenReturn(resp);
   requestSequence.expect(patchTx);
   
   Error error = client->lockUser("testuser");
   ASSERT_FALSE(error);
}

// Unlock user operations tests


TEST_F(UserFixture, UnlockUserShouldSucceed)
{
   expectUserLookup("testuser", responseBody);
   expectLockOperation("4", false);
   
   Error error = client->unlockUser("testuser");
   ASSERT_FALSE(error);
}


TEST_F(UserFixture, UnlockUserShouldFailWithEmptyResult)
{
   expectUserLookup("testuser", emptyResponseBody);
   
   Error error = client->unlockUser("testuser");
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserNotFoundError));
}


TEST_F(UserFixture, UnlockUserShouldFailWithMultipleResults)
{
   expectUserLookup("testuser", multipleResponseBody);
   
   Error error = client->unlockUser("testuser");
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::TooManyUsersFoundError));
}


TEST_F(UserFixture, UnlockUserShouldFailWithIncorrectUsername)
{
   expectUserLookup("testuser", responseBodyIncorrectUsername);
   
   Error error = client->unlockUser("testuser");
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserMismatchError));
}


TEST_F(UserFixture, UnlockUserShouldFailWithHttpErrorOnGet)
{
   expectUserLookup("testuser", "", http::status::InternalServerError);
   
   Error error = client->unlockUser("testuser");
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserServiceError));
}


TEST_F(UserFixture, UnlockUserShouldFailWithHttpErrorOnPatch)
{
   expectUserLookup("testuser", responseBody);
   
   auto* patchTx = new MockTransaction();
   http::Request req;
   expectedLockPatchRequest(req, "4", false);
   http::Response resp;
   resp.setStatusCode(http::status::InternalServerError);
   patchTx->when(req).thenReturn(resp);
   requestSequence.expect(patchTx);
   
   Error error = client->unlockUser("testuser");
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserServiceError));
}


TEST_F(UserFixture, UnlockUserShouldSucceedWithNoContent)
{
   expectUserLookup("testuser", responseBody);
   
   auto* patchTx = new MockTransaction();
   http::Request req;
   expectedLockPatchRequest(req, "4", false);
   http::Response resp;
   resp.setStatusCode(http::status::NoContent);
   patchTx->when(req).thenReturn(resp);
   requestSequence.expect(patchTx);
   
   Error error = client->unlockUser("testuser");
   ASSERT_FALSE(error);
}

// Delete user operations tests


TEST_F(UserFixture, DeleteUserShouldSucceed)
{
   expectUserLookup("testuser", responseBody);
   expectDeleteOperation("4");
   
   Error error = client->deleteUser("testuser");
   ASSERT_FALSE(error);
}

// Set admin operations tests


TEST_F(UserFixture, SetAdminShouldSetAdminToTrue)
{
   expectUserLookup("testuser", responseBody);
   expectAdminOperation("4", true);
   
   Error error = client->setAdmin("testuser", true);
   ASSERT_FALSE(error);
}


TEST_F(UserFixture, SetAdminShouldSetAdminToFalse)
{
   expectUserLookup("testuser", responseBody);
   expectAdminOperation("4", false);
   
   Error error = client->setAdmin("testuser", false);
   ASSERT_FALSE(error);
}


TEST_F(UserFixture, SetAdminShouldFailWithEmptyResult)
{
   expectUserLookup("testuser", emptyResponseBody);
   
   Error error = client->setAdmin("testuser", true);
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserNotFoundError));
}


TEST_F(UserFixture, SetAdminShouldFailWithMultipleResults)
{
   expectUserLookup("testuser", multipleResponseBody);
   
   Error error = client->setAdmin("testuser", true);
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::TooManyUsersFoundError));
}


TEST_F(UserFixture, SetAdminShouldFailWithIncorrectUsername)
{
   expectUserLookup("testuser", responseBodyIncorrectUsername);
   
   Error error = client->setAdmin("testuser", true);
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserMismatchError));
}


TEST_F(UserFixture, SetAdminShouldFailWithHttpErrorOnGet)
{
   expectUserLookup("testuser", "", http::status::InternalServerError);
   
   Error error = client->setAdmin("testuser", true);
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserServiceError));
}


TEST_F(UserFixture, SetAdminShouldFailWithHttpErrorOnPatch)
{
   expectUserLookup("testuser", responseBody);
   
   auto* patchTx = new MockTransaction();
   http::Request req;
   expectedAdminPatchRequest(req, "4", true);
   http::Response resp;
   resp.setStatusCode(http::status::InternalServerError);
   patchTx->when(req).thenReturn(resp);
   requestSequence.expect(patchTx);
   
   Error error = client->setAdmin("testuser", true);
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserServiceError));
}

// Update last sign in operations tests


TEST_F(UserFixture, UpdateLastSignInShouldSucceed)
{
   expectUserLookup("testuser", responseBody);
   
   const auto signInTime = boost::posix_time::second_clock::universal_time();
   expectLastSignInOperation("4", signInTime);
   
   Error error = client->updateLastSignIn("testuser", signInTime);
   ASSERT_FALSE(error);
}


TEST_F(UserFixture, UpdateLastSignInShouldFailWithEmptyResult)
{
   expectUserLookup("testuser", emptyResponseBody);
   
   const auto signInTime = boost::posix_time::second_clock::universal_time();
   Error error = client->updateLastSignIn("testuser", signInTime);
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserNotFoundError));
}


TEST_F(UserFixture, UpdateLastSignInShouldFailWithMultipleResults)
{
   expectUserLookup("testuser", multipleResponseBody);
   
   const auto signInTime = boost::posix_time::second_clock::universal_time();
   Error error = client->updateLastSignIn("testuser", signInTime);
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::TooManyUsersFoundError));
}


TEST_F(UserFixture, UpdateLastSignInShouldFailWithIncorrectUsername)
{
   expectUserLookup("testuser", responseBodyIncorrectUsername);
   
   const auto signInTime = boost::posix_time::second_clock::universal_time();
   Error error = client->updateLastSignIn("testuser", signInTime);
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserMismatchError));
}


TEST_F(UserFixture, UpdateLastSignInShouldFailWithHttpErrorOnGet)
{
   expectUserLookup("testuser", "", http::status::InternalServerError);
   
   const auto signInTime = boost::posix_time::second_clock::universal_time();
   Error error = client->updateLastSignIn("testuser", signInTime);
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserServiceError));
}


TEST_F(UserFixture, UpdateLastSignInShouldFailWithHttpErrorOnPatch)
{
   expectUserLookup("testuser", responseBody);
   
   const auto signInTime = boost::posix_time::second_clock::universal_time();
   auto* patchTx = new MockTransaction();
   http::Request req;
   expectedLastSignInRequest(req, "4", signInTime);
   http::Response resp;
   resp.setStatusCode(http::status::InternalServerError);
   patchTx->when(req).thenReturn(resp);
   requestSequence.expect(patchTx);
   
   Error error = client->updateLastSignIn("testuser", signInTime);
   ASSERT_EQ(error.getCode(), static_cast<int>(errc::UserServiceError));
}

// Ensure user operations tests


TEST_F(UserFixture, EnsureUserShouldCreateUserWhenItDoesNotExist)
{
   expectUserEmailLookup("testuser@test.com", emptyResponseBody);
   expectCreateUserOperation("testuser@test.com", reponseBodyCreateUser);
   
   const auto result = client->ensureUser("testuser@test.com");
   ASSERT_TRUE(result);
   
   const auto& user = result.value();
   verifyBasicScimUser(user);
   ASSERT_EQ(user.userName, "testuser@test.com");
}


TEST_F(UserFixture, EnsureUserShouldReturnExistingUser)
{
   expectUserEmailLookup("test.user@test.com", responseBodyUserExists);
   
   const auto result = client->ensureUser("test.user@test.com");
   ASSERT_TRUE(result);
   
   const auto& user = result.value();
   verifyBasicScimUser(user);
   ASSERT_EQ(user.userName, "testuser@test.com");
}


TEST_F(UserFixture, EnsureUserShouldFailWithHttpErrorOnGet)
{
   expectUserEmailLookup("test.user@test.com", "", http::status::InternalServerError);
   
   const auto result = client->ensureUser("test.user@test.com");
   ASSERT_FALSE(result);
   ASSERT_EQ(result.error().getCode(), static_cast<int>(errc::UserServiceError));
}


TEST_F(UserFixture, EnsureUserShouldFailWithHttpErrorOnPost)
{
   expectUserEmailLookup("test.user@test.com", emptyResponseBody);
   
   auto* postTx = new MockTransaction();
   http::Request req;
   expectedPostUserRequest(req, "test.user@test.com");
   http::Response resp;
   resp.setStatusCode(http::status::InternalServerError);
   postTx->when(req).thenReturn(resp);
   requestSequence.expect(postTx);
   
   const auto result = client->ensureUser("test.user@test.com");
   ASSERT_FALSE(result);
   ASSERT_EQ(result.error().getCode(), static_cast<int>(errc::UserServiceError));
}


TEST_F(UserFixture, EnsureUserShouldFailWithMalformedJsonResponse)
{
   expectUserEmailLookup("test.user@test.com", R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 1,
  "Resources": [
   {
      "id": "2",
      "meta": {
         "resourceType": "User",
         "created": "2024-06-25T13:11:15",
         "lastModified": "2024-06-25T13:11:15",
         "location": "/Users/2",
         "version": "cea2c5deff652a90"
      },
      "userName": 12345,
      "active": true,
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
         "admin": false,
         "posixUserId": 1001,
         "posixUserName": "testuser",
         "homeDirectory": "/home/testuser",
         "locked": false,
         "lastSignIn": ""
      }
   }]
})");
   
   const auto result = client->ensureUser("test.user@test.com");
   ASSERT_FALSE(result);
   ASSERT_EQ(result.error().getCode(), static_cast<int>(errc::ScimParseError));
}

} // namespace user_service
} // namespace server
} // namespace rstudio