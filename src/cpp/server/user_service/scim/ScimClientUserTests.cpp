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
#include <tests/TestThat.hpp>

#include "ScimClientTestFixture.hpp"

namespace rstudio {
namespace server {
namespace user_service {

TEST_CASE_METHOD(ScimClientTestFixture, "ScimClient User Tests", "[scim][user]")
{
   SECTION("Lock user operations")
   {
      SECTION("should succeed")
      {
         expectUserLookup("testuser", responseBody);
         expectLockOperation("4", true);
         
         Error error = client->lockUser("testuser");
         REQUIRE_FALSE(error);
      }

      SECTION("should fail with empty result")
      {
         expectUserLookup("testuser", emptyResponseBody);
         
         Error error = client->lockUser("testuser");
         expectErrorCode(error, errc::UserNotFoundError);
      }

      SECTION("should fail with multiple results")
      {
         expectUserLookup("testuser", multipleResponseBody);
         
         Error error = client->lockUser("testuser");
         expectErrorCode(error, errc::TooManyUsersFoundError);
      }

      SECTION("should fail with incorrect username")
      {
         expectUserLookup("testuser", responseBodyIncorrectUsername);
         
         Error error = client->lockUser("testuser");
         expectErrorCode(error, errc::UserMismatchError);
      }

      SECTION("should fail with HTTP error on GET")
      {
         expectUserLookup("testuser", "", http::status::InternalServerError);
         
         Error error = client->lockUser("testuser");
         expectErrorCode(error, errc::UserServiceError);
      }

      SECTION("should fail with HTTP error on PATCH")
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
         expectErrorCode(error, errc::UserServiceError);
      }

      SECTION("should succeed with 204 No Content")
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
         REQUIRE_FALSE(error);
      }
   }

   SECTION("Unlock user operations")
   {
      SECTION("should succeed")
      {
         expectUserLookup("testuser", responseBody);
         expectLockOperation("4", false);
         
         Error error = client->unlockUser("testuser");
         REQUIRE_FALSE(error);
      }

      SECTION("should fail with empty result")
      {
         expectUserLookup("testuser", emptyResponseBody);
         
         Error error = client->unlockUser("testuser");
         expectErrorCode(error, errc::UserNotFoundError);
      }

      SECTION("should fail with multiple results")
      {
         expectUserLookup("testuser", multipleResponseBody);
         
         Error error = client->unlockUser("testuser");
         expectErrorCode(error, errc::TooManyUsersFoundError);
      }

      SECTION("should fail with incorrect username")
      {
         expectUserLookup("testuser", responseBodyIncorrectUsername);
         
         Error error = client->unlockUser("testuser");
         expectErrorCode(error, errc::UserMismatchError);
      }

      SECTION("should fail with HTTP error on GET")
      {
         expectUserLookup("testuser", "", http::status::InternalServerError);
         
         Error error = client->unlockUser("testuser");
         expectErrorCode(error, errc::UserServiceError);
      }

      SECTION("should fail with HTTP error on PATCH")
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
         expectErrorCode(error, errc::UserServiceError);
      }

      SECTION("should succeed with 204 No Content")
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
         REQUIRE_FALSE(error);
      }
   }

   SECTION("Delete user operations")
   {
      SECTION("should succeed")
      {
         expectUserLookup("testuser", responseBody);
         expectDeleteOperation("4");
         
         Error error = client->deleteUser("testuser");
         REQUIRE_FALSE(error);
      }

      // Additional test cases for delete would be similar to lock/unlock
   }

   SECTION("Set admin operations")
   {
      SECTION("should set admin to true")
      {
         expectUserLookup("testuser", responseBody);
         expectAdminOperation("4", true);
         
         Error error = client->setAdmin("testuser", true);
         REQUIRE_FALSE(error);
      }

      SECTION("should set admin to false")
      {
         expectUserLookup("testuser", responseBody);
         expectAdminOperation("4", false);
         
         Error error = client->setAdmin("testuser", false);
         REQUIRE_FALSE(error);
      }

      SECTION("should fail with empty result")
      {
         expectUserLookup("testuser", emptyResponseBody);
         
         Error error = client->setAdmin("testuser", true);
         expectErrorCode(error, errc::UserNotFoundError);
      }

      SECTION("should fail with multiple results")
      {
         expectUserLookup("testuser", multipleResponseBody);
         
         Error error = client->setAdmin("testuser", true);
         expectErrorCode(error, errc::TooManyUsersFoundError);
      }

      SECTION("should fail with incorrect username")
      {
         expectUserLookup("testuser", responseBodyIncorrectUsername);
         
         Error error = client->setAdmin("testuser", true);
         expectErrorCode(error, errc::UserMismatchError);
      }

      SECTION("should fail with HTTP error on GET")
      {
         expectUserLookup("testuser", "", http::status::InternalServerError);
         
         Error error = client->setAdmin("testuser", true);
         expectErrorCode(error, errc::UserServiceError);
      }

      SECTION("should fail with HTTP error on PATCH")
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
         expectErrorCode(error, errc::UserServiceError);
      }
   }

   SECTION("Update last sign in operations")
   {
      SECTION("should succeed")
      {
         expectUserLookup("testuser", responseBody);
         
         const auto signInTime = boost::posix_time::second_clock::universal_time();
         expectLastSignInOperation("4", signInTime);
         
         Error error = client->updateLastSignIn("testuser", signInTime);
         REQUIRE_FALSE(error);
      }

      SECTION("should fail with empty result")
      {
         expectUserLookup("testuser", emptyResponseBody);
         
         const auto signInTime = boost::posix_time::second_clock::universal_time();
         Error error = client->updateLastSignIn("testuser", signInTime);
         expectErrorCode(error, errc::UserNotFoundError);
      }

      SECTION("should fail with multiple results")
      {
         expectUserLookup("testuser", multipleResponseBody);
         
         const auto signInTime = boost::posix_time::second_clock::universal_time();
         Error error = client->updateLastSignIn("testuser", signInTime);
         expectErrorCode(error, errc::TooManyUsersFoundError);
      }

      SECTION("should fail with incorrect username")
      {
         expectUserLookup("testuser", responseBodyIncorrectUsername);
         
         const auto signInTime = boost::posix_time::second_clock::universal_time();
         Error error = client->updateLastSignIn("testuser", signInTime);
         expectErrorCode(error, errc::UserMismatchError);
      }

      SECTION("should fail with HTTP error on GET")
      {
         expectUserLookup("testuser", "", http::status::InternalServerError);
         
         const auto signInTime = boost::posix_time::second_clock::universal_time();
         Error error = client->updateLastSignIn("testuser", signInTime);
         expectErrorCode(error, errc::UserServiceError);
      }

      SECTION("should fail with HTTP error on PATCH")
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
         expectErrorCode(error, errc::UserServiceError);
      }
   }

   SECTION("Ensure user operations")
   {
      SECTION("should create user when it doesn't exist")
      {
         expectUserEmailLookup("testuser@test.com", emptyResponseBody);
         expectCreateUserOperation("testuser@test.com", reponseBodyCreateUser);
         
         const auto result = client->ensureUser("testuser@test.com");
         REQUIRE(result);
         
         const auto& user = result.value();
         verifyBasicScimUser(user);
         REQUIRE(user.userName == "testuser@test.com");
      }

      SECTION("should return existing user")
      {
         expectUserEmailLookup("test.user@test.com", responseBodyUserExists);
         
         const auto result = client->ensureUser("test.user@test.com");
         REQUIRE(result);
         
         const auto& user = result.value();
         verifyBasicScimUser(user);
         REQUIRE(user.userName == "testuser@test.com");
      }

      SECTION("should fail with HTTP error on GET")
      {
         expectUserEmailLookup("test.user@test.com", "", http::status::InternalServerError);
         
         const auto result = client->ensureUser("test.user@test.com");
         REQUIRE_FALSE(result);
         expectErrorCode(result.error(), errc::UserServiceError);
      }

      SECTION("should fail with HTTP error on POST")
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
         REQUIRE_FALSE(result);
         expectErrorCode(result.error(), errc::UserServiceError);
      }

      SECTION("should fail with malformed JSON response")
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
         REQUIRE_FALSE(result);
         expectErrorCode(result.error(), errc::ScimParseError);
      }
   }
}

} // namespace user_service
} // namespace server
} // namespace rstudio
