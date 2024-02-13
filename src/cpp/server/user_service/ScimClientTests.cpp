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

#include <tests/TestThat.hpp>

#include "ScimClient.hpp"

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

struct MockSendRequest
{
   http::Response response_;
   Error error_;
};

class MockSendRequestSequence
{
 public:
   Error sendRequest(const http::Request& request, http::Response* response)
   {
      response->assign(mockSendRequest_[num]->response_);
      return mockSendRequest_[num++]->error_;
   }

   // function called expect for adding MockSendRequest that allows chaining
   MockSendRequestSequence& expect(MockSendRequest* mockSendRequest)
   {
      if (mockSendRequest != nullptr)
      {
         mockSendRequest_.push_back(mockSendRequest);
      }
      return *this;
   }

 private:
   std::vector<MockSendRequest*> mockSendRequest_;
   int num{0};
};

test_context("ScimClient Tests")
{
   test_that("Lock user should succeed")
   {
      MockSendRequest mockGetRequestReponse;
      mockGetRequestReponse.response_.setBody(responseBody);
      mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
      mockGetRequestReponse.error_ = Success();

      MockSendRequest mockPatchRequestResponse;
      mockPatchRequestResponse.response_.setStatusCode(http::status::Ok);
      mockPatchRequestResponse.error_ = Success();

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockGetRequestReponse)
          .expect(&mockPatchRequestResponse);

      ScimClient scimClient(
          [&](const http::Request& request, http::Response* response)
          { return requestSequence.sendRequest(request, response); });

      Error error = scimClient.lockUser("testuser");
      expect_true(!error);
   }

    test_that("Unlock user should succeed")
    {
        MockSendRequest mockGetRequestReponse;
        mockGetRequestReponse.response_.setBody(responseBody);
        mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
        mockGetRequestReponse.error_ = Success();

        MockSendRequest mockPatchRequestResponse;
        mockPatchRequestResponse.response_.setStatusCode(http::status::Ok);
        mockPatchRequestResponse.error_ = Success();

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestReponse)
            .expect(&mockPatchRequestResponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });

        Error error = scimClient.unlockUser("testuser");
        expect_true(!error);
    }

    test_that("Unlock user not found should error")
    { 
        MockSendRequest mockGetRequestReponse;
        mockGetRequestReponse.response_.setBody(emptyResponseBody);
        mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
        mockGetRequestReponse.error_ = Success();

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestReponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });

        Error error = scimClient.unlockUser("testuser");
        expect_true(error);
    }

    test_that("Lock user not found should error")
    {
        MockSendRequest mockGetRequestReponse;
        mockGetRequestReponse.response_.setBody(emptyResponseBody);
        mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
        mockGetRequestReponse.error_ = Success();
        
        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestReponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });

        Error error = scimClient.lockUser("testuser");
        expect_true(error);
    }

    test_that("Unlock user multiple found should error")
    {
        MockSendRequest mockGetRequestReponse;
        mockGetRequestReponse.response_.setBody(multipleResponseBody);
        mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
        mockGetRequestReponse.error_ = Success();

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestReponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });

        Error error = scimClient.unlockUser("testuser");
        expect_true(error);
    }

    test_that("Lock user multiple found should error")
    {
        MockSendRequest mockGetRequestReponse;
        mockGetRequestReponse.response_.setBody(multipleResponseBody);
        mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
        mockGetRequestReponse.error_ = Success();

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestReponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });

        Error error = scimClient.lockUser("testuser");
        expect_true(error);
    }

    test_that("Unlock user http status error should error")
    {
        MockSendRequest mockGetRequestReponse;
        mockGetRequestReponse.response_.setBody(responseBody);
        mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
        mockGetRequestReponse.error_ = Success();

        MockSendRequest mockPatchRequestResponse;
        mockPatchRequestResponse.response_.setStatusCode(http::status::InternalServerError);
        mockPatchRequestResponse.error_ = Success();

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestReponse)
            .expect(&mockPatchRequestResponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });

        Error error = scimClient.unlockUser("testuser");
        expect_true(error);
    }

    test_that("Lock user http status error should error")
    {
        MockSendRequest mockGetRequestReponse;
        mockGetRequestReponse.response_.setBody(responseBody);
        mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
        mockGetRequestReponse.error_ = Success();

        MockSendRequest mockPatchRequestResponse;
        mockPatchRequestResponse.response_.setStatusCode(http::status::InternalServerError);
        mockPatchRequestResponse.error_ = Success();

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestReponse)
            .expect(&mockPatchRequestResponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });

        Error error = scimClient.lockUser("testuser");
        expect_true(error);
    }
    
    test_that("Unlock user 204 (No Content) should succeed")
    {
        MockSendRequest mockGetRequestReponse;
        mockGetRequestReponse.response_.setBody(responseBody);
        mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
        mockGetRequestReponse.error_ = Success();

        MockSendRequest mockPatchRequestResponse;
        mockPatchRequestResponse.response_.setStatusCode(http::status::NoContent);
        mockPatchRequestResponse.error_ = Success();

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestReponse)
            .expect(&mockPatchRequestResponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });

        Error error = scimClient.unlockUser("testuser");
        expect_true(!error);
    }

    test_that("Lock user 204 (No Content) should succeed")
    {
        MockSendRequest mockGetRequestReponse;
        mockGetRequestReponse.response_.setBody(responseBody);
        mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
        mockGetRequestReponse.error_ = Success();

        MockSendRequest mockPatchRequestResponse;
        mockPatchRequestResponse.response_.setStatusCode(http::status::NoContent);
        mockPatchRequestResponse.error_ = Success();

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestReponse)
            .expect(&mockPatchRequestResponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });
        
        Error error = scimClient.lockUser("testuser");
        expect_true(!error);
    }

    test_that("Unlock user get request error should error")
    {
        MockSendRequest mockGetRequestResponse;
        mockGetRequestResponse.error_ = systemError(
            boost::system::errc::not_supported,
            "Unable to lock user, SCIM response is malformed",
            ERROR_LOCATION);

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestResponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });

        Error error = scimClient.unlockUser("testuser");
        expect_true(error);
    }

    test_that("Lock user get request error should error")
    {
        MockSendRequest mockGetRequestResponse;
        mockGetRequestResponse.error_ = systemError(
            boost::system::errc::not_supported,
            "Unable to lock user, SCIM response is malformed",
            ERROR_LOCATION);

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestResponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });
        
        Error error = scimClient.lockUser("testuser");
        expect_true(error);
    }

    test_that("Unlock user patch request error should error")
    {
        MockSendRequest mockGetRequestReponse;
        mockGetRequestReponse.response_.setBody(responseBody);
        mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
        mockGetRequestReponse.error_ = Success();

        MockSendRequest mockPatchRequestResponse;
        mockPatchRequestResponse.response_.setStatusCode(http::status::InternalServerError);
        mockPatchRequestResponse.error_ = systemError(
            boost::system::errc::not_supported,
            "Unable to lock user, SCIM response is malformed",
            ERROR_LOCATION);

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestReponse)
            .expect(&mockPatchRequestResponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });

        Error error = scimClient.unlockUser("testuser");
        expect_true(error);
    }

    test_that("Lock user patch request error should error")
    {
        MockSendRequest mockGetRequestReponse;
        mockGetRequestReponse.response_.setBody(responseBody);
        mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
        mockGetRequestReponse.error_ = Success();

        MockSendRequest mockPatchRequestResponse;
        mockPatchRequestResponse.response_.setStatusCode(http::status::InternalServerError);
        mockPatchRequestResponse.error_ = systemError(
            boost::system::errc::not_supported,
            "Unable to lock user, SCIM response is malformed",
            ERROR_LOCATION);

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestReponse)
            .expect(&mockPatchRequestResponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });
        
        Error error = scimClient.lockUser("testuser");
        expect_true(error);
    }

    test_that("Unlock user verifies correct username")
    {
        MockSendRequest mockGetRequestReponse;
        mockGetRequestReponse.response_.setBody(responseBodyIncorrectUsername);
        mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
        mockGetRequestReponse.error_ = Success();

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestReponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });
        
        Error error = scimClient.unlockUser("testuser");
        expect_true(error);
    }

    test_that("Lock user verifies correct username")
    {
        MockSendRequest mockGetRequestReponse;
        mockGetRequestReponse.response_.setBody(responseBodyIncorrectUsername);
        mockGetRequestReponse.response_.setStatusCode(http::status::Ok);
        mockGetRequestReponse.error_ = Success();

        MockSendRequestSequence requestSequence;
        requestSequence.expect(&mockGetRequestReponse);

        ScimClient scimClient(
            [&](const http::Request& request, http::Response* response)
            { return requestSequence.sendRequest(request, response); });
        
        Error error = scimClient.lockUser("testuser");
        expect_true(error);
    }
}

} // namespace user_service
} // namespace server
} // namespace rstudio
