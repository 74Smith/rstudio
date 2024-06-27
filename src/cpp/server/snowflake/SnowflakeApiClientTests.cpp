/*
 * SnowflakeApiClientTests.cpp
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

#include <core/http/URL.hpp>

#include "SnowflakeApiClient.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace snowflake {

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
         return systemError(
             boost::system::errc::not_supported,
             "No mock transactions defined",
             ERROR_LOCATION);
      }
      // get the expected request
      const auto& expectedRequest = mockTransactions_[num]->request_;
      if (!compare(expectedRequest, request))
      {
         return systemError(
             boost::system::errc::not_supported,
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
                        if (header.name == "Content-Length") return true; 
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
             expected.uri() == actual.uri() &&
             expected.host() == actual.host() &&
             expectedBody == actualBody && headersMatch;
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

static constexpr const char* refreshRolesResponseBody = R"(
{
   "data": [
      [
         "[ \"DEVELOPER\", \"\\\"APP GROUP - SNOWFLAKE-DEV - DEVELOPER\\\"\", \"PUBLIC\", \"TUTORIAL\" ]"
      ]
   ]
})";

static constexpr const char* emptyRolesResponseBody = R"(
{
   "data": [
      [
         "[]"
      ]
   ]
})";

void expectedGetRolesRequest(http::Request& expectedRequest,
                                             const std::string& issuer,
                                             const std::string& token)
{
   http::URL url(issuer);
   expectedRequest.setMethod("POST");
   expectedRequest.setUri("/api/v2/statements/");
   expectedRequest.setHost(url.host());
   expectedRequest.addHeader("Authorization", "Bearer " + token);
   expectedRequest.addHeader("Content-Type", "application/json");
   expectedRequest.addHeader("Accept", "application/json");
   expectedRequest.addHeader("User-Agent", kUserAgent);

   json::Object requestBody;
   requestBody["statement"] = "SELECT CURRENT_AVAILABLE_ROLES()";
   requestBody["timeout"] = 60;
   expectedRequest.setBody(requestBody.write());
}

test_context("SnowflakeApiClient Tests")
{
   test_that("Get current available roles should succeed")
   {
      SnowflakeAccount account;
      account.client.issuer = "https://test.snowflakecomputing.com/oauth";
      const std::string token = "token";

      http::Request expectedRequest;
      expectedGetRolesRequest(expectedRequest, account.client.issuer, token);

      http::Response response;
      response.setBody(refreshRolesResponseBody);
      response.setStatusCode(http::status::Ok);

      MockTransaction mockTransaction;
      mockTransaction.when(expectedRequest).thenReturn(response);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockTransaction);

      SnowflakeApiClient client(
         [&](const http::Request& request, http::Response* response)
         {
            return requestSequence.sendRequest(request, response);
         });

      auto result = client.getCurrentAvailableRoles(account, token);
      expect_true(result);

      const auto roles = result.value();
      expect_equal(roles.getSize(), 4);
      expect_equal(roles[0].getString(), "DEVELOPER");
      expect_equal(roles[1].getString(), "\"APP GROUP - SNOWFLAKE-DEV - DEVELOPER\"");
      expect_equal(roles[2].getString(), "PUBLIC");
      expect_equal(roles[3].getString(), "TUTORIAL");
   }

   test_that("Get current available roles empty result should succeed")
   {
      SnowflakeAccount account;
      account.client.issuer = "https://test.snowflakecomputing.com/oauth";
      const std::string token = "token";

      http::Request expectedRequest;
      expectedGetRolesRequest(expectedRequest, account.client.issuer, token);

      http::Response response;
      response.setBody(emptyRolesResponseBody);
      response.setStatusCode(http::status::Ok);

      MockTransaction mockTransaction;
      mockTransaction.when(expectedRequest).thenReturn(response);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockTransaction);

      SnowflakeApiClient client(
         [&](const http::Request& request, http::Response* response)
         {
            return requestSequence.sendRequest(request, response);
         });

      auto result = client.getCurrentAvailableRoles(account, token);
      expect_true(result);

      const auto roles = result.value();
      expect_equal(roles.getSize(), 0);
   }

   test_that("Get current available roles http error should fail")
   {
      SnowflakeAccount account;
      account.client.issuer = "https://test.snowflakecomputing.com/oauth";
      const std::string token = "token";

      http::Request expectedRequest;
      expectedGetRolesRequest(expectedRequest, account.client.issuer, token);

      http::Response response;
      response.setBody(refreshRolesResponseBody);
      response.setStatusCode(http::status::InternalServerError);

      MockTransaction mockTransaction;
      mockTransaction.when(expectedRequest).thenReturn(response);

      MockSendRequestSequence requestSequence;
      requestSequence.expect(&mockTransaction);

      SnowflakeApiClient client(
         [&](const http::Request& request, http::Response* response)
         {
            return requestSequence.sendRequest(request, response);
         });

      auto result = client.getCurrentAvailableRoles(account, token);
      expect_false(result);
   }
}

} // namespace snowflake
} // namespace server
} // namespace rstudio
