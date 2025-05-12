/*
 * ScimClientTests.cpp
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
#include <algorithm>
#include <tests/TestThat.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/DateTime.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include "ScimClient.hpp"
#include "ScimClientErrors.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace user_service {

static constexpr const char* responseBody = R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 1,
  "Resources": [
    {
      "id": "4",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": 
      {
        "posixUserName": "testuser"
      }
    }
  ]
})";

static constexpr const char* emptyResponseBody = R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 0,
  "Resources": [
  ]
})";

static constexpr const char* multipleResponseBody = R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 2,
  "Resources": [
    {
      "id": "4",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": 
      {
        "posixUserName": "testuser"
      }
    },
    {
      "id": "5",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": 
      {
        "posixUserName": "testuser2"
      }
    }
  ]
})";

static constexpr const char* responseBodyIncorrectUsername = R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:ListResponse"],
  "totalResults": 1,
  "Resources": [
    {
      "id": "4",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": 
      {
        "posixUserName": "testuser2"
      }
    }
  ]
})";

static constexpr const char* responseBodyUserExists = R"(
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
      "userName": "testuser@test.com",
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
})";

static constexpr const char* reponseBodyCreateUser = R"(
{
  "schemas": [
    "urn:ietf:params:scim:schemas:core:2.0:User",
    "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
  ],
  "id": "2",
  "meta": {
    "resourceType": "User",
    "created": "2024-06-25T13:11:15",
    "lastModified": "2024-06-25T13:11:15",
    "location": "/Users/2",
    "version": "cea2c5deff652a90"
  },
  "userName": "testuser@test.com",
  "active": true,
  "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
    "admin": false,
    "posixUserId": 1001,
    "posixUserName": "testuser",
    "homeDirectory": "/home/testuser",
    "locked": false,
    "lastSignIn": ""
  }
}
)";

static constexpr const char* responseBodyOidcUserCreated = R"(
{
   "schemas": [
      "urn:ietf:params:scim:schemas:core:2.0:User",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
   ],
   "id": "2",
   "meta": {
      "resourceType": "User",
      "created": "2024-06-25T13:11:15",
      "lastModified": "2024-06-25T13:11:15",
      "location": "/Users/2",
      "version": "cea2c5deff652a90"
   },
   "userName": "test.user@test.com",
   "active": true,
   "emails": [
      {
         "type": "work",
         "primary": true,
         "value": "test.user@test.com"
      }
   ],
   "displayName": "Test User",
   "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
      "admin": false,
      "posixUserId": 1001,
      "posixUserName": "testuser",
      "homeDirectory": "/home/testuser",
      "locked": false,
      "lastSignIn": ""
   }
})";

static constexpr const char* responseBodyOidcUserExists = R"(
{
   "schemas": [
      "urn:ietf:params:scim:schemas:core:2.0:User",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
   ],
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
         "userName": "test.user@test.com",
         "active": true,
         "emails": [
            {
               "type": "work",
               "primary": true,
               "value": "test.user@test.com"
            }
         ],
         "displayName": "Test User",
         "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
            "admin": false,
            "posixUserId": 1001,
            "posixUserName": "testuser",
            "homeDirectory": "/home/testuser",
            "locked": false,
            "lastSignIn": ""
         }
      }
   ]
})";

std::string encodeFilter(std::string filterString)
{
   boost::replace_all(filterString, " ", "%20");
   boost::replace_all(filterString, "\"", "%22");
   return filterString;
}

class MockTransaction
{
 public:
   MockTransaction& when(const http::Request& request)
   {
      request_.assign(request);
      return *this;
   }

   void thenReturn(const http::Response& response)
   {
      response_.assign(response);
   }

 private:
   http::Request request_;
   http::Response response_;
   Error error_;

   friend class MockSendRequestSequence;
};

class MockSendRequestSequence
{
 public:
   Error sendRequest(const http::Request& request, http::Response* response)
   {
      if (mockTransactions_.empty())
      {
         return systemError(boost::system::errc::not_supported,
                            "No mock transactions defined",
                            ERROR_LOCATION);
      }
      // get the expected request
      const auto& expectedRequest = mockTransactions_[num]->request_;
      if (!compare(expectedRequest, request))
      {
         return systemError(boost::system::errc::not_supported,
                            "Unexpected request",
                            ERROR_LOCATION);
      }
      // get the response
      response->assign(mockTransactions_[num++]->response_);
      return Success();
   }

   bool compare(const http::Request& expected, const http::Request& actual)
   {
      // iterate through headers to compare
      const auto headersMatch =
          std::all_of(expected.headers().begin(),
                      expected.headers().end(),
                      [&actual](const http::Header& header)
                      {
                         if (header.name == "Content-Length")
                            return true;
                         return actual.containsHeader(header.name) &&
                                actual.headerValue(header.name) == header.value;
                      });
      auto expectedBody = expected.body();
      boost::replace_all(expectedBody, " ", "");
      boost::replace_all(expectedBody, "\n", "");
      auto actualBody = actual.body();
      boost::replace_all(actualBody, " ", "");
      boost::replace_all(actualBody, "\n", "");

      return expected.method() == actual.method() &&
             expected.uri() == actual.uri() && expectedBody == actualBody &&
             headersMatch;
   }

   // function called expect for adding a MockTransaction that allows chaining
   MockSendRequestSequence& expect(MockTransaction* mockTransaction)
   {
      if (mockTransaction != nullptr)
      {
         mockTransactions_.push_back(mockTransaction);
      }
      return *this;
   }

 private:
   std::vector<MockTransaction*> mockTransactions_;
   int num{0};
};

void expectedGetUserIdRequest(http::Request& expectedGetRequest)
{
   expectedGetRequest.setMethod("GET");
   expectedGetRequest.setUri(
       encodeFilter("/scim/v2/Users?filter=" + std::string(kUserExtSchema) +
                    ":posixUserName eq \"testuser\""));
   expectedGetRequest.setHeader("Content-Type", "application/json");
   expectedGetRequest.setHeader("Accept", "application/json");
}

void expectedDeleteUserIdRequest(http::Request& expectedGetRequest,
                              const std::string& userId)
{
   expectedGetRequest.setMethod("DELETE");
   expectedGetRequest.setUri(
       encodeFilter("/scim/v2/Users/" + userId));
   expectedGetRequest.setHeader("Content-Type", "application/json");
   expectedGetRequest.setHeader("Accept", "application/json");
}

void expectedLockPatchRequest(http::Request& expectedPatchRequest,
                              const std::string& userId,
                              const bool locked)
{
   expectedPatchRequest.setMethod("PATCH");
   expectedPatchRequest.setUri("/scim/v2/Users/" + userId);
   expectedPatchRequest.setHeader("Content-Type", "application/json");
   expectedPatchRequest.setHeader("Accept", "application/json");
   const std::string lockedString = locked ? "true" : "false";
   expectedPatchRequest.setBody(R"({
   "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
   "Operations": [
      {
         "op": "replace",
         "path": ")" + std::string(kUserExtSchema) + R"(:locked",
         "value": )" + lockedString + R"(
      }
   ]
})");
}

void expectedAdminPatchRequest(http::Request& expectedPatchRequest,
                               const std::string& userId,
                               const bool admin)
{
   expectedPatchRequest.setMethod("PATCH");
   expectedPatchRequest.setUri("/scim/v2/Users/" + userId);
   expectedPatchRequest.setHeader("Content-Type", "application/json");
   expectedPatchRequest.setHeader("Accept", "application/json");
   const std::string adminString = admin ? "true" : "false";
   expectedPatchRequest.setBody(R"({
   "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
   "Operations": [
      {
         "op": "replace",
         "path": ")" + std::string(kUserExtSchema) + R"(:admin",
         "value": )" + adminString + R"(
      }
   ]
})");

}

void expectedLastSignInRequest(http::Request& expectedPatchRequest,
                               const std::string& userId,
                               const boost::posix_time::ptime& signInTime)
{
   expectedPatchRequest.setMethod("PATCH");
   expectedPatchRequest.setUri("/scim/v2/Users/" + userId);
   expectedPatchRequest.setHeader("Content-Type", "application/json");
   expectedPatchRequest.setHeader("Accept", "application/json");
   std::string time = date_time::format(signInTime, date_time::kIso8601Format);
   expectedPatchRequest.setBody(R"(
{
  "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
  "Operations": [
    {
      "op": "replace",
      "value": {
         ")" + std::string(kUserExtSchema) +
                                R"(": {
            "lastSignIn": ")" + time +
                                R"("
         }
      }
    }
  ]
})");
}

void expectedGetUserRequest(http::Request& expectedGetRequest,
                            const std::string& username)
{
   expectedGetRequest.setMethod("GET");
   expectedGetRequest.setUri(
       encodeFilter("/scim/v2/Users?filter=userName eq \"" + username + "\""));
   expectedGetRequest.setHeader("Content-Type", "application/json");
   expectedGetRequest.setHeader("Accept", "application/json");
}

void expectedPostUserRequest(http::Request& expectedPostRequest,
                             const std::string& username)
{
   expectedPostRequest.setMethod("POST");
   expectedPostRequest.setUri("/scim/v2/Users");
   expectedPostRequest.setHeader("Content-Type", "application/json");
   expectedPostRequest.setHeader("Accept", "application/json");
   expectedPostRequest.setBody(R"(
{
  "schemas": ["urn:ietf:params:scim:schemas:core:2.0:User", ")" +
                               std::string(kUserExtSchema) + R"("],
  "userName": ")" + username + R"(",
  "active": true,
   ")" + std::string(kUserExtSchema) +
                               R"(": {
      "locked": false
   }
})");
}

void expectedPatchUserRequest(http::Request& expectedPatchRequest)
{
   expectedPatchRequest.setMethod("PATCH");
   expectedPatchRequest.setUri("/scim/v2/Users/2");
   expectedPatchRequest.setHeader("Content-Type", "application/json");
   expectedPatchRequest.setHeader("Accept", "application/json");
}

test_context("ScimClient Tests")
{
   test_that("Lock user should succeed")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(responseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      http::Request expectedPatchRequest;
      expectedLockPatchRequest(expectedPatchRequest, "4", true);
      http::Response patchResponse;
      patchResponse.setStatusCode(http::status::Ok);

      MockTransaction mockPatchTransaction;
      mockPatchTransaction.when(expectedPatchRequest).thenReturn(patchResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPatchTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.lockUser("testuser");
      expect_true(!error);
   }

   test_that("Delete user should succeed")
   {
      // setup a get transaction
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(responseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      // setup delete transaction
      http::Request expectedDeleteRequest;
      expectedDeleteUserIdRequest(expectedDeleteRequest, "4");
      http::Response deleteResponse;
      deleteResponse.setStatusCode(http::status::NoContent);

      MockTransaction mockDeleteTransaction;
      mockDeleteTransaction.when(expectedDeleteRequest).thenReturn(deleteResponse);

      // setup request sequencing
      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockDeleteTransaction);

      // make calls
      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.deleteUser("testuser");
      expect_true(!error);
   }

   test_that("Unlock user should succeed")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(responseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      http::Request expectedPatchRequest;
      expectedLockPatchRequest(expectedPatchRequest, "4", false);
      http::Response patchResponse;
      patchResponse.setStatusCode(http::status::Ok);

      MockTransaction mockPatchTransaction;
      mockPatchTransaction.when(expectedPatchRequest).thenReturn(patchResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPatchTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.unlockUser("testuser");
      expect_true(!error);
   }

   test_that("Unlock user empty result should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(emptyResponseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.unlockUser("testuser");
      auto expectedError = Error(errc::UserNotFoundError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Lock user empty result should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(emptyResponseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.lockUser("testuser");
      expect_true(error);
   }

   test_that("Unlock user multiple results should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(multipleResponseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.unlockUser("testuser");
      auto expectedError = Error(errc::TooManyUsersFoundError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Lock user multiple results should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(multipleResponseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.lockUser("testuser");
      auto expectedError = Error(errc::TooManyUsersFoundError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Unlock user http status error should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(responseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      http::Request expectedPatchRequest;
      expectedLockPatchRequest(expectedPatchRequest, "4", false);
      http::Response patchResponse;
      patchResponse.setStatusCode(http::status::InternalServerError);

      MockTransaction mockPatchTransaction;
      mockPatchTransaction.when(expectedPatchRequest).thenReturn(patchResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPatchTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.unlockUser("testuser");
      auto expectedError = Error(errc::UserServiceError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Lock user http status error should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(responseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      http::Request expectedPatchRequest;
      expectedLockPatchRequest(expectedPatchRequest, "4", true);
      http::Response patchResponse;
      patchResponse.setStatusCode(http::status::InternalServerError);

      MockTransaction mockPatchTransaction;
      mockPatchTransaction.when(expectedPatchRequest).thenReturn(patchResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPatchTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.lockUser("testuser");
      auto expectedError = Error(errc::UserServiceError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Unlock user 204 (No Content) succeeds")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(responseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      http::Request expectedPatchRequest;
      expectedLockPatchRequest(expectedPatchRequest, "4", false);
      http::Response patchResponse;
      patchResponse.setStatusCode(http::status::NoContent);

      MockTransaction mockPatchTransaction;
      mockPatchTransaction.when(expectedPatchRequest).thenReturn(patchResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPatchTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.unlockUser("testuser");
      expect_true(!error);
   }

   test_that("Lock user 204 (No Content) succeeds")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(responseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      http::Request expectedPatchRequest;
      expectedLockPatchRequest(expectedPatchRequest, "4", true);
      http::Response patchResponse;
      patchResponse.setStatusCode(http::status::NoContent);

      MockTransaction mockPatchTransaction;
      mockPatchTransaction.when(expectedPatchRequest).thenReturn(patchResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPatchTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.lockUser("testuser");
      expect_true(!error);
   }

   test_that("Unlock user get request error should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setStatusCode(http::status::InternalServerError);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.unlockUser("testuser");
      auto expectedError = Error(errc::UserServiceError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Lock user get request error should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setStatusCode(http::status::InternalServerError);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.lockUser("testuser");
      auto expectedError = Error(errc::UserServiceError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Unlock user verifies correct username")
   {
      MockTransaction mockGetTransaction;
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(responseBodyIncorrectUsername);
      getResponse.setStatusCode(http::status::Ok);
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.unlockUser("testuser");
      auto expectedError = Error(errc::UserMismatchError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Lock user verifies correct username")
   {
      MockTransaction mockGetTransaction;
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(responseBodyIncorrectUsername);
      getResponse.setStatusCode(http::status::Ok);
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.lockUser("testuser");
      auto expectedError = Error(errc::UserMismatchError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Set Admin to true for user succeeds")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);

      http::Response getResponse;
      getResponse.setBody(responseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      http::Request expectedPatchRequest;
      expectedAdminPatchRequest(expectedPatchRequest, "4", true);

      http::Response patchResponse;
      patchResponse.setStatusCode(http::status::Ok);

      MockTransaction mockPatchTransaction;
      mockPatchTransaction.when(expectedPatchRequest).thenReturn(patchResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPatchTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.setAdmin("testuser", true);
      expect_true(!error);
   }

   test_that("Set Admin to false for user succeeds")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);

      http::Response getResponse;
      getResponse.setBody(responseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      http::Request expectedPatchRequest;
      expectedAdminPatchRequest(expectedPatchRequest, "4", false);

      http::Response patchResponse;
      patchResponse.setStatusCode(http::status::Ok);

      MockTransaction mockPatchTransaction;
      mockPatchTransaction.when(expectedPatchRequest).thenReturn(patchResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPatchTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.setAdmin("testuser", false);
      expect_true(!error);
   }

   test_that("Set Admin for user empty result should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);

      http::Response getResponse;
      getResponse.setBody(emptyResponseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.setAdmin("testuser", true);
      auto expectedError = Error(errc::UserNotFoundError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Set Admin for user multiple results should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);

      http::Response getResponse;
      getResponse.setBody(multipleResponseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.setAdmin("testuser", true);
      auto expectedError = Error(errc::TooManyUsersFoundError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Set Admin for user PATCH request error should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);

      http::Response getResponse;
      getResponse.setBody(responseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      http::Request expectedPatchRequest;
      expectedAdminPatchRequest(expectedPatchRequest, "4", true);

      http::Response patchResponse;
      patchResponse.setStatusCode(http::status::InternalServerError);

      MockTransaction mockPatchTransaction;
      mockPatchTransaction.when(expectedPatchRequest).thenReturn(patchResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPatchTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.setAdmin("testuser", true);
      auto expectedError = Error(errc::UserServiceError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Set Admin for user GET request error should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);

      http::Response getResponse;
      getResponse.setStatusCode(http::status::InternalServerError);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.setAdmin("testuser", true);
      auto expectedError = Error(errc::UserServiceError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Set Admin verifies correct username")
   {
      MockTransaction mockGetTransaction;
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(responseBodyIncorrectUsername);
      getResponse.setStatusCode(http::status::Ok);
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.setAdmin("testuser", true);
      auto expectedError = Error(errc::UserMismatchError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Update last sign in succeeds")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(responseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      http::Request expectedPatchRequest;
      const auto signInTime = boost::posix_time::second_clock::universal_time();
      expectedLastSignInRequest(expectedPatchRequest, "4", signInTime);
      http::Response patchResponse;
      patchResponse.setStatusCode(http::status::Ok);

      MockTransaction mockPatchTransaction;
      mockPatchTransaction.when(expectedPatchRequest).thenReturn(patchResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPatchTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.updateLastSignIn("testuser", signInTime);
      expect_true(!error);
   }

   test_that("Update last sign in empty result should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(emptyResponseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.updateLastSignIn(
          "testuser", boost::posix_time::second_clock::universal_time());
      auto expectedError = Error(errc::UserNotFoundError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Update last sign in multiple results should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(multipleResponseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.updateLastSignIn(
          "testuser", boost::posix_time::second_clock::universal_time());
      auto expectedError = Error(errc::TooManyUsersFoundError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Update last sign in http status error should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(responseBody);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      http::Request expectedPatchRequest;
      const auto signInTime = boost::posix_time::second_clock::universal_time();
      expectedLastSignInRequest(expectedPatchRequest, "4", signInTime);
      http::Response patchResponse;
      patchResponse.setStatusCode(http::status::InternalServerError);

      MockTransaction mockPatchTransaction;
      mockPatchTransaction.when(expectedPatchRequest).thenReturn(patchResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPatchTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.updateLastSignIn("testuser", signInTime);
      auto expectedError = Error(errc::UserServiceError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Update last sign in get request error should error")
   {
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setStatusCode(http::status::InternalServerError);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.updateLastSignIn(
          "testuser", boost::posix_time::second_clock::universal_time());
      auto expectedError = Error(errc::UserServiceError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Update last sign in verifies correct username")
   {
      MockTransaction mockGetTransaction;
      http::Request expectedGetRequest;
      expectedGetUserIdRequest(expectedGetRequest);
      http::Response getResponse;
      getResponse.setBody(responseBodyIncorrectUsername);
      getResponse.setStatusCode(http::status::Ok);
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.updateLastSignIn(
          "testuser", boost::posix_time::second_clock::universal_time());
      auto expectedError = Error(errc::UserMismatchError, ERROR_LOCATION);
      expect_true(error == expectedError);
   }

   test_that("Can ensure user from username, user does not exist")
   {
      http::Request expectedGetRequest;
      expectedGetUserRequest(expectedGetRequest, "testuser@test.com");
      http::Response getResponse;
      getResponse.setBody(emptyResponseBody);
      getResponse.setStatusCode(http::status::Ok);

      http::Request expectedPostRequest;
      expectedPostUserRequest(expectedPostRequest, "testuser@test.com");
      http::Response postResponse;
      postResponse.setBody(reponseBodyCreateUser);
      postResponse.setStatusCode(http::status::Created);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);
      MockTransaction mockPostTransaction;
      mockPostTransaction.when(expectedPostRequest).thenReturn(postResponse);
      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPostTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      const auto ensureUserResult = scimClient.ensureUser("testuser@test.com");
      expect_true(ensureUserResult);
      const auto user = ensureUserResult.value();
      expect_equal(user.id, "2");
      expect_equal(user.version, "cea2c5deff652a90");
      expect_equal(user.userName, "testuser@test.com");
      expect_equal(user.email, "");
      expect_equal(user.givenName, "");
      expect_equal(user.familyName, "");
      expect_equal(user.displayName, "");
      expect_equal(user.active, true);
      expect_equal(user.admin, false);
      expect_equal(user.userId, 1001);
      expect_equal(user.posixName, "testuser");
      expect_equal(user.password, "");
      expect_equal(user.homeDirectory, "/home/testuser");
      expect_equal(user.locked, false);
      expect_equal(user.lastSignIn, "");
      expect_equal(user.created, "2024-06-25T13:11:15");
      expect_equal(user.lastModified, "2024-06-25T13:11:15");
   }

   test_that("Can ensure user from username, user exists")
   {
      http::Request expectedGetRequest;
      expectedGetUserRequest(expectedGetRequest, "test.user@test.com");
      http::Response getResponse;
      getResponse.setBody(responseBodyUserExists);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      const auto ensureUserResult = scimClient.ensureUser("test.user@test.com");
      expect_true(ensureUserResult);
      const auto user = ensureUserResult.value();
      expect_equal(user.id, "2");
      expect_equal(user.version, "cea2c5deff652a90");
      expect_equal(user.userName, "testuser@test.com");
      expect_equal(user.email, "");
      expect_equal(user.givenName, "");
      expect_equal(user.familyName, "");
      expect_equal(user.displayName, "");
      expect_equal(user.active, true);
      expect_equal(user.admin, false);
      expect_equal(user.userId, 1001);
      expect_equal(user.posixName, "testuser");
      expect_equal(user.password, "");
      expect_equal(user.homeDirectory, "/home/testuser");
      expect_equal(user.locked, false);
      expect_equal(user.lastSignIn, "");
      expect_equal(user.created, "2024-06-25T13:11:15");
      expect_equal(user.lastModified, "2024-06-25T13:11:15");
   }

   test_that("Ensure user returns an error if the GET request fails")
   {
      http::Request expectedGetRequest;
      expectedGetUserRequest(expectedGetRequest, "test.user@test.com");
      http::Response getResponse;
      getResponse.setStatusCode(http::status::InternalServerError);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      const auto ensureUserResult = scimClient.ensureUser("test.user@test.com");
      expect_true(!ensureUserResult);
      auto expectedError = Error(errc::UserServiceError, ERROR_LOCATION);
      expect_true(ensureUserResult.error() == expectedError);
   }

   test_that("Ensure user returns an error if the POST request fails")
   {
      http::Request expectedGetRequest;
      expectedGetUserRequest(expectedGetRequest, "test.user@test.com");
      http::Response getResponse;
      getResponse.setBody(emptyResponseBody);
      getResponse.setStatusCode(http::status::Ok);

      http::Request expectedPostRequest;
      expectedPostUserRequest(expectedPostRequest, "test.user@test.com");
      http::Response postResponse;
      postResponse.setStatusCode(http::status::InternalServerError);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);
      MockTransaction mockPostTransaction;

      mockPostTransaction.when(expectedPostRequest).thenReturn(postResponse);
      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPostTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      const auto ensureUserResult = scimClient.ensureUser("test.user@test.com");
      expect_true(!ensureUserResult);
      auto expectedError = Error(errc::UserServiceError, ERROR_LOCATION);
      expect_true(ensureUserResult.error() == expectedError);
   }

   test_that("Ensure user returns an error if the SCIM response contains "
             "malformed json")
   {
      http::Request expectedGetRequest;
      expectedGetUserRequest(expectedGetRequest, "test.user@test.com");
      http::Response getResponse;
      getResponse.setBody(R"(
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

      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      const auto ensureUserResult = scimClient.ensureUser("test.user@test.com");
      expect_true(!ensureUserResult);
      auto expectedError = Error(errc::ScimParseError, ERROR_LOCATION);
      expect_true(ensureUserResult.error() == expectedError);
   }

   test_that("Can provision user from OpenID claims")
   {
      json::Object claims;
      claims["email"] = "test.user@test.com";
      claims["userName"] = "test.user@test.com";
      claims["givenName"] = "Test";
      claims["familyName"] = "User";
      claims["displayName"] = "Test User";

      http::Request expectedGetRequest;
      expectedGetUserRequest(expectedGetRequest, "test.user@test.com");
      http::Response getResponse;
      getResponse.setBody(emptyResponseBody);
      getResponse.setStatusCode(http::status::Ok);

      http::Request expectedPostRequest;
      expectedPostUserRequest(expectedPostRequest, "test.user@test.com");
      expectedPostRequest.setBody(
          R"(
{
   "schemas": [
      "urn:ietf:params:scim:schemas:core:2.0:User",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
   ],
   "userName": "test.user@test.com",
   "emails": [
      {
         "type": "work",
         "primary": true,
         "value": "test.user@test.com"
      }
   ],
   "displayName": "Test User",
   "active": true,
   "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
      "locked": false
   }
})");
      http::Response postResponse;
      postResponse.setBody(responseBodyOidcUserCreated);
      postResponse.setStatusCode(http::status::Created);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);
      MockTransaction mockPostTransaction;
      mockPostTransaction.when(expectedPostRequest).thenReturn(postResponse);
      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPostTransaction);

      AttributeOptions openIdOptions = {
          .emailAttribute = "email",
          .nameAttribute = "displayName",
      };

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); },
          openIdOptions);

      const auto provisionUserResult = scimClient.ensureUser(
          "test.user@test.com", claims, AuthProtocol::OpenId);
      expect_true(provisionUserResult);
      const auto user = provisionUserResult.value();
      expect_equal(user.id, "2");
      expect_equal(user.version, "cea2c5deff652a90");
      expect_equal(user.userName, "test.user@test.com");
      expect_equal(user.email, "test.user@test.com");
      // not supported yet
      expect_equal(user.givenName, "");
      // not supported yet
      expect_equal(user.familyName, "");
      expect_equal(user.displayName, "Test User");
      expect_equal(user.active, true);
      expect_equal(user.admin, false);
      expect_equal(user.userId, 1001);
      expect_equal(user.posixName, "testuser");
      expect_equal(user.password, "");
      expect_equal(user.homeDirectory, "/home/testuser");
      expect_equal(user.locked, false);
      expect_equal(user.lastSignIn, "");
      expect_equal(user.created, "2024-06-25T13:11:15");
      expect_equal(user.lastModified, "2024-06-25T13:11:15");
   }

   test_that("Can provision user from OpenID claims with additional extension "
             "attributes")
   {
      json::Object claims;
      claims["email"] = "test.user@test.com";
      claims["userName"] = "test.user@test.com";
      claims["givenName"] = "Test";
      claims["familyName"] = "User";
      claims["displayName"] = "Test User";
      claims["posixUserId"] = "1001";
      claims["posixUserName"] = "testuser";
      claims["homeDirectory"] = "/home/testuser";

      http::Request expectedGetRequest;
      expectedGetUserRequest(expectedGetRequest, "test.user@test.com");
      http::Response getResponse;
      getResponse.setBody(emptyResponseBody);
      getResponse.setStatusCode(http::status::Ok);

      http::Request expectedPostRequest;
      expectedPostUserRequest(expectedPostRequest, "test.user@test.com");
      expectedPostRequest.setBody(
          R"(
{
   "schemas": [
      "urn:ietf:params:scim:schemas:core:2.0:User",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
   ],
   "userName": "test.user@test.com",
   "emails": [
      {
         "type": "work",
         "primary": true,
         "value": "test.user@test.com"
      }
   ],
   "displayName": "Test User",
   "active": true,
   "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
      "posixUserId": 1001,
      "posixUserName": "testuser",
      "homeDirectory": "/home/testuser",
      "locked": false
   }
})");
      http::Response postResponse;
      postResponse.setBody(responseBodyOidcUserCreated);
      postResponse.setStatusCode(http::status::Created);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);
      MockTransaction mockPostTransaction;
      mockPostTransaction.when(expectedPostRequest).thenReturn(postResponse);
      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPostTransaction);

      AttributeOptions openIdOptions = {.emailAttribute = "email",
                                        .nameAttribute = "displayName",
                                        .posixIdAttribute = "posixUserId",
                                        .posixNameAttribute = "posixUserName",
                                        .homeDirectoryAttribute =
                                            "homeDirectory"};

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); },
          openIdOptions);

      const auto provisionUserResult = scimClient.ensureUser(
          "test.user@test.com", claims, AuthProtocol::OpenId);
      expect_true(provisionUserResult);
   }

   test_that("Can return existing user from OpenID claims")
   {
      json::Object claims;
      claims["email"] = "test.user@test.com";
      claims["userName"] = "test.user@test.com";
      claims["givenName"] = "Test";
      claims["familyName"] = "User";
      claims["displayName"] = "Test User";

      http::Request expectedGetRequest;
      expectedGetUserRequest(expectedGetRequest, "test.user@test.com");
      http::Response getResponse;
      getResponse.setBody(responseBodyOidcUserExists);
      getResponse.setStatusCode(http::status::Ok);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      AttributeOptions openIdOptions = {
          .emailAttribute = "email",
          .nameAttribute = "displayName",
      };

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); },
          openIdOptions);

      const auto provisionUserResult = scimClient.ensureUser(
          "test.user@test.com", claims, AuthProtocol::OpenId);

      expect_true(provisionUserResult);

      const auto user = provisionUserResult.value();
      expect_equal(user.id, "2");
      expect_equal(user.version, "cea2c5deff652a90");
      expect_equal(user.userName, "test.user@test.com");
      expect_equal(user.email, "test.user@test.com");
      // not supported yet
      expect_equal(user.givenName, "");
      // not supported yet
      expect_equal(user.familyName, "");
      expect_equal(user.displayName, "Test User");
      expect_equal(user.active, true);
      expect_equal(user.admin, false);
      expect_equal(user.userId, 1001);
      expect_equal(user.posixName, "testuser");
      expect_equal(user.homeDirectory, "/home/testuser");
      expect_equal(user.locked, false);
   }

   test_that("Ensure user from OpenID claims returns an error if the GET "
             "request fails")
   {
      json::Object claims;
      claims["email"] = "test.user@test.com";
      claims["userName"] = "test.user@test.com";
      claims["givenName"] = "Test";
      claims["familyName"] = "User";
      claims["displayName"] = "Test User";

      http::Request expectedGetRequest;
      expectedGetUserRequest(expectedGetRequest, "test.user@test.com");
      http::Response getResponse;
      getResponse.setStatusCode(http::status::InternalServerError);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction);

      AttributeOptions openIdOptions = {
          .emailAttribute = "email",
          .nameAttribute = "displayName",
      };

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); },
          openIdOptions);

      const auto provisionUserResult = scimClient.ensureUser(
          "test.user@test.com", claims, AuthProtocol::OpenId);

      expect_true(!provisionUserResult);
      auto expectedError = Error(errc::UserServiceError, ERROR_LOCATION);
      expect_true(provisionUserResult.error() == expectedError);
   }

   test_that("Ensure user from OpenID claims sends PATCH request if user "
             "exists but has changed")
   {
      json::Object claims;
      claims["email"] = "newemail@test.com";
      claims["userName"] = "test.user@test.com";
      claims["displayName"] = "New Name";
      claims["posixUserId"] = "2000";
      claims["posixUserName"] = "newuser";
      claims["homeDirectory"] = "/home/newuser";

      http::Request expectedGetRequest;
      expectedGetUserRequest(expectedGetRequest, "test.user@test.com");
      http::Response getResponse;
      getResponse.setBody(responseBodyOidcUserExists);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);

      http::Request expectedPatchRequest;
      expectedPatchUserRequest(expectedPatchRequest);
      expectedPatchRequest.setBody(R"(
{
   "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
   "Operations": [
      {
         "op": "replace",
         "value": 
         {
            "displayName": "New Name",
            "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
               "posixUserId": 2000,
               "posixUserName": "newuser",
               "homeDirectory": "/home/newuser"
            }
         }
      },
      {
         "op": "replace",
         "path": "emails",
         "value": [
            {
               "type": "work",
               "primary": true,
               "value": "newemail@test.com"
            }
         ]
      }
   ]
})");
      http::Response patchResponse;
      patchResponse.setStatusCode(http::status::Ok);

      MockTransaction mockPatchTransaction;
      mockPatchTransaction.when(expectedPatchRequest).thenReturn(patchResponse);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPatchTransaction);

      AttributeOptions openIdOptions = {.emailAttribute = "email",
                                        .nameAttribute = "displayName",
                                        .posixIdAttribute = "posixUserId",
                                        .posixNameAttribute = "posixUserName",
                                        .homeDirectoryAttribute =
                                            "homeDirectory"};

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); },
          openIdOptions);

      const auto provisionUserResult = scimClient.ensureUser(
          "test.user@test.com", claims, AuthProtocol::OpenId);
      expect_true(provisionUserResult);
   }

   test_that("Can provision user from SAML attributes")
   {
      json::Object attributes;
      attributes["email"] = "test.user@test.com";
      attributes["userName"] = "test.user@test.com";
      attributes["givenName"] = "Test";
      attributes["familyName"] = "User";
      attributes["displayName"] = "Test User";

      http::Request expectedGetRequest;
      expectedGetUserRequest(expectedGetRequest, "test.user@test.com");
      http::Response getResponse;
      getResponse.setBody(emptyResponseBody);
      getResponse.setStatusCode(http::status::Ok);

      http::Request expectedPostRequest;
      expectedPostUserRequest(expectedPostRequest, "test.user@test.com");
      expectedPostRequest.setBody(
          R"(
{
   "schemas": [
      "urn:ietf:params:scim:schemas:core:2.0:User",
      "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User"
   ],
   "userName": "test.user@test.com",
   "emails": [
      {
         "type": "work",
         "primary": true,
         "value": "test.user@test.com"
      }
   ],
   "displayName": "Test User",
   "active": true,
   "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
      "locked": false
   }
})");
      http::Response postResponse;
      postResponse.setBody(responseBodyOidcUserCreated);
      postResponse.setStatusCode(http::status::Created);

      MockTransaction mockGetTransaction;
      mockGetTransaction.when(expectedGetRequest).thenReturn(getResponse);
      MockTransaction mockPostTransaction;
      mockPostTransaction.when(expectedPostRequest).thenReturn(postResponse);
      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetTransaction).expect(&mockPostTransaction);

      AttributeOptions samlOptions = {
          .emailAttribute = "email",
          .nameAttribute = "displayName",
      };

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); },
          {}, samlOptions);

      const auto provisionUserResult = scimClient.ensureUser(
          "test.user@test.com", attributes, AuthProtocol::Saml);
      expect_true(provisionUserResult);
      const auto user = provisionUserResult.value();
      expect_equal(user.id, "2");
      expect_equal(user.version, "cea2c5deff652a90");
      expect_equal(user.userName, "test.user@test.com");
      expect_equal(user.email, "test.user@test.com");
      // not supported yet
      expect_equal(user.givenName, "");
      // not supported yet
      expect_equal(user.familyName, "");
      expect_equal(user.displayName, "Test User");
      expect_equal(user.active, true);
      expect_equal(user.admin, false);
      expect_equal(user.userId, 1001);
      expect_equal(user.posixName, "testuser");
      expect_equal(user.password, "");
      expect_equal(user.homeDirectory, "/home/testuser");
      expect_equal(user.locked, false);
      expect_equal(user.lastSignIn, "");
      expect_equal(user.created, "2024-06-25T13:11:15");
      expect_equal(user.lastModified, "2024-06-25T13:11:15");
   }
}

} // namespace user_service
} // namespace server
} // namespace rstudio
