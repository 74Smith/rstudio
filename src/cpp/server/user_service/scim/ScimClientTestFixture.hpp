/*
 * ScimClientTestFixture.hpp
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

#ifndef SERVER_USER_SERVICE_SCIM_SCIM_CLIENT_TEST_FIXTURE_HPP
#define SERVER_USER_SERVICE_SCIM_SCIM_CLIENT_TEST_FIXTURE_HPP

#include <gtest/gtest.h>
#include <shared_core/Error.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <memory>
#include <vector>
#include <algorithm>
#include <boost/algorithm/string/replace.hpp>

#include "ScimClientTestsCommon.hpp"
#include "ScimClientErrors.hpp"
#include "ScimClient.hpp"

namespace rstudio {
namespace server {
namespace user_service {

// Forward declarations
class MockTransaction;
class MockSendRequestSequence;

// Mock classes for testing
class MockTransaction
{
public:
   MockTransaction& when(const core::http::Request& request)
   {
      request_.assign(request);
      return *this;
   }

   void thenReturn(const core::http::Response& response)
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

class ScimClientTestFixture : public ::testing::Test
{
protected:
   MockSendRequestSequence requestSequence;
   std::unique_ptr<ScimClient> client;

   ScimClientTestFixture()
   {
      client = std::make_unique<ScimClient>(
         [this](const http::Request& req, http::Response* resp) {
            return requestSequence.sendRequest(req, resp);
         });
   }

   virtual ~ScimClientTestFixture() {}

   // User lookup helpers
   MockTransaction* expectUserLookup(const std::string& username, 
                                   const std::string& responseBody,
                                   http::status::Code status = http::status::Ok)
   {
      auto* tx = new MockTransaction();
      http::Request req;
      expectedGetUserIdRequest(req);
      http::Response resp;
      resp.setBody(responseBody);
      resp.setStatusCode(status);
      tx->when(req).thenReturn(resp);
      requestSequence.expect(tx);
      return tx;
   }
   
   MockTransaction* expectUserEmailLookup(const std::string& email, 
                                       const std::string& responseBody,
                                       http::status::Code status = http::status::Ok)
   {
      auto* tx = new MockTransaction();
      http::Request req;
      expectedGetUserRequest(req, email);
      http::Response resp;
      resp.setBody(responseBody);
      resp.setStatusCode(status);
      tx->when(req).thenReturn(resp);
      requestSequence.expect(tx);
      return tx;
   }
   
   // User operation helpers
   MockTransaction* expectLockOperation(const std::string& userId, bool locked)
   {
      auto* tx = new MockTransaction();
      http::Request req;
      expectedLockPatchRequest(req, userId, locked);
      http::Response resp;
      resp.setStatusCode(http::status::Ok);
      tx->when(req).thenReturn(resp);
      requestSequence.expect(tx);
      return tx;
   }
   
   MockTransaction* expectAdminOperation(const std::string& userId, bool admin)
   {
      auto* tx = new MockTransaction();
      http::Request req;
      expectedAdminPatchRequest(req, userId, admin);
      http::Response resp;
      resp.setStatusCode(http::status::Ok);
      tx->when(req).thenReturn(resp);
      requestSequence.expect(tx);
      return tx;
   }
   
   MockTransaction* expectLastSignInOperation(const std::string& userId, 
                                          const boost::posix_time::ptime& signInTime)
   {
      auto* tx = new MockTransaction();
      http::Request req;
      expectedLastSignInRequest(req, userId, signInTime);
      http::Response resp;
      resp.setStatusCode(http::status::Ok);
      tx->when(req).thenReturn(resp);
      requestSequence.expect(tx);
      return tx;
   }
   
   MockTransaction* expectDeleteOperation(const std::string& userId)
   {
      auto* tx = new MockTransaction();
      http::Request req;
      expectedDeleteUserIdRequest(req, userId);
      http::Response resp;
      resp.setStatusCode(http::status::NoContent);
      tx->when(req).thenReturn(resp);
      requestSequence.expect(tx);
      return tx;
   }
   
   MockTransaction* expectCreateUserOperation(const std::string& email, const std::string& responseBody)
   {
      auto* tx = new MockTransaction();
      http::Request req;
      expectedPostUserRequest(req, email);
      http::Response resp;
      resp.setBody(responseBody);
      resp.setStatusCode(http::status::Created);
      tx->when(req).thenReturn(resp);
      requestSequence.expect(tx);
      return tx;
   }
   
   // Group operation helpers
   MockTransaction* expectGroupLookup(const std::string& groupName, 
                                    const std::string& responseBody,
                                    http::status::Code status = http::status::Ok)
   {
      auto* tx = new MockTransaction();
      http::Request req;
      expectedGetGroupRequest(req, groupName);
      http::Response resp;
      resp.setBody(responseBody);
      resp.setStatusCode(status);
      tx->when(req).thenReturn(resp);
      requestSequence.expect(tx);
      return tx;
   }
   
   MockTransaction* expectCreateGroupOperation(const std::string& groupName, 
                                           const std::string& memberName,
                                           const std::string& responseBody)
   {
      auto* tx = new MockTransaction();
      http::Request req;
      expectedCreateGroupRequest(req, groupName, memberName);
      http::Response resp;
      resp.setBody(responseBody);
      resp.setStatusCode(http::status::Created);
      tx->when(req).thenReturn(resp);
      requestSequence.expect(tx);
      return tx;
   }
   
   MockTransaction* expectAddToGroupOperation(const std::string& groupId,
                                          const std::string& memberName)
   {
      auto* tx = new MockTransaction();
      http::Request req;
      expectedPatchGroupRequest(req, groupId, memberName);
      http::Response resp;
      resp.setStatusCode(http::status::Ok);
      tx->when(req).thenReturn(resp);
      requestSequence.expect(tx);
      return tx;
   }
   
   // Verification helpers
   void verifyBasicScimUser(const ScimUser& user)
   {
      ASSERT_EQ(user.id, "2");
      ASSERT_EQ(user.version, "cea2c5deff652a90");
      ASSERT_TRUE(user.active);
      ASSERT_FALSE(user.admin);
      ASSERT_EQ(user.userId, 1001);
      ASSERT_EQ(user.posixName, "testuser");
      ASSERT_EQ(user.homeDirectory, "/home/testuser");
      ASSERT_FALSE(user.locked);
      ASSERT_EQ(user.lastSignIn, "");
      ASSERT_EQ(user.created, "2024-06-25T13:11:15");
      ASSERT_EQ(user.lastModified, "2024-06-25T13:11:15");
   }

   void expectErrorCode(const Error& error, errc::errc_t code)
   {
      auto expectedError = Error("scimClient", static_cast<int>(code), "", ERROR_LOCATION);
      ASSERT_EQ(error, expectedError);
   }
};

} // namespace user_service
} // namespace server
} // namespace rstudio

#endif // SERVER_USER_SERVICE_SCIM_SCIM_CLIENT_TEST_FIXTURE_HPP
