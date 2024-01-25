/*
 * AuthTokenStoreTests.cpp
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

#include <boost/optional.hpp>

#include <shared_core/DateTime.hpp>

#include <core/http/AsyncConnection.hpp>
#include <core/json/JsonRpc.hpp>

#include "UserServiceRpc.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace user_service {

namespace {

class MockAsyncConnection : public core::http::AsyncConnection
{
 public:
   MockAsyncConnection(const http::Request& request)
   {
      request_.assign(request);
   }

   bool writeReponseCalled{false};

   virtual boost::asio::io_service& ioService() override { return ioService_; }

   virtual const core::http::Request& request() const override
   {
      return request_;
   }

   virtual core::http::Response& response() override { return response_; }

   virtual void writeResponse(bool close, Socket::Handler handler) override
   {
      writeReponseCalled = true;
   }

   virtual void writeResponse(const http::Response& response,
                              bool close,
                              const http::Headers& extraHeaders,
                              Socket::Handler handler) override
   {
   }

   virtual void writeResponseHeaders(Socket::Handler handler) override {}
   virtual void writeError(const Error& error) override {}
   virtual void continueParsing() override {}
   virtual void setData(const boost::any& data) override {}
   virtual boost::any getData() override { return boost::any(); }
   virtual const std::string& username() const override { return empty_; }
   virtual void setUsername(const std::string& username) override {}
   virtual const std::string& handlerPrefix() const override { return empty_; }
   virtual void setHandlerPrefix(const std::string& prefix) override {}

   virtual void asyncReadSome(boost::asio::mutable_buffers_1 buffers,
                              Handler handler) override
   {
   }
   virtual void asyncWrite(const boost::asio::const_buffers_1& buffer,
                           Handler handler) override
   {
   }
   virtual void asyncWrite(const std::vector<boost::asio::const_buffer>& buffers,
                           Handler handler) override
   {
   }
   virtual void close() override {}

 private:
   core::http::Request request_;
   core::http::Response response_;
   boost::asio::io_service ioService_;
   std::string empty_;
};

typedef std::function<Result<std::string>(const std::string& name,
                           Scope scope,
                           boost::posix_time::ptime expiry,
                           const std::string& plainTextToken,
                           bool shouldHash,
                           bool isEphemeral)>
    AddValidTokenHandler;

typedef std::function<bool(const std::string& name)> RevokeTokenHandler;

const auto defaultAddValidTokenHandler = [](const std::string& name,
                                            Scope scope,
                                            boost::posix_time::ptime expiry,
                                            const std::string& plainTextToken,
                                            bool shouldHash,
                                            bool isEphemeral) -> Result<std::string>
{ return plainTextToken; };

const auto defaultRevokeTokenHandler = [](const std::string& name) -> bool
{ return true; };

class MockTokenStore : public IAuthTokenStore
{
 public:
   MockTokenStore(
       AddValidTokenHandler addValidTokenHandler = defaultAddValidTokenHandler,
       RevokeTokenHandler revokeTokenHandler = defaultRevokeTokenHandler)
       : addValidTokenHandler_(addValidTokenHandler),
         revokeTokenHandler_(revokeTokenHandler)
   {
   }

   TokenMap tokenMap_;

   virtual bool validateRequest(const core::http::Request& request) override
   {
      return true;
   }

   virtual Result<std::string> addValidToken(const std::string& name,
                              Scope scope,
                              boost::posix_time::ptime expiry,
                              const std::string& plainTextToken = std::string(),
                              bool shouldHash = true,
                              bool isEphemeral = false,
                              const std::string& filePath = std::string()) override
   {
      tokenMap_[name] =
          Token{name,
                plainTextToken,
                plainTextToken,
                filePath,
                boost::posix_time::second_clock::universal_time(),
                expiry,
                boost::posix_time::second_clock::universal_time(),
                scope,
                shouldHash,
                isEphemeral};
      return addValidTokenHandler_(
          name, scope, expiry, plainTextToken, shouldHash, isEphemeral);
   }

   virtual bool isTokenEphemeral(const std::string& name) override
   {
      auto findToken = tokenMap_.find(name);
      if (findToken == tokenMap_.end())
         return false;
      return findToken->second.isEphemeral;
   }

   virtual bool revokeToken(const std::string& name) override
   {
      return revokeTokenHandler_(name);
   }

   virtual const TokenMap& getTokens() override { return tokenMap_; }

 private:
   AddValidTokenHandler addValidTokenHandler_;
   RevokeTokenHandler revokeTokenHandler_;
};

void validateErrorResponse(boost::shared_ptr<MockAsyncConnection> connection,
                           int expectedError)
{
   expect_true(connection->writeReponseCalled);
   json::JsonRpcResponse jsonRpcResponse;
   const auto result = json::JsonRpcResponse::parse(
       connection->response().body(), &jsonRpcResponse);
   expect_true(result);
   expect_true(jsonRpcResponse.error().isObject());
   auto errorObject = jsonRpcResponse.error().getObject();
   expect_true(errorObject["code"].getInt() == json::errc::ExecutionError);
   expect_true(errorObject.hasMember("error"));
   expect_true(errorObject["error"].isObject());
   auto systemErrorObject = errorObject["error"].getObject();
   expect_true(systemErrorObject.hasMember("code"));
   expect_true(systemErrorObject["code"].getInt() == expectedError);
}

void validateTokenCreatedResponse(
    boost::shared_ptr<MockAsyncConnection> connection)
{
   expect_true(connection->writeReponseCalled);
   json::JsonRpcResponse jsonRpcResponse;
   const auto result = json::JsonRpcResponse::parse(
       connection->response().body(), &jsonRpcResponse);
   expect_true(result);
   expect_true(jsonRpcResponse.result().getBool());
   expect_true(jsonRpcResponse.hasField("token"));
   std::string token;
   Error error = jsonRpcResponse.getField("token", &token);
   expect_false(error);
}

void validateListTokensReponse(
    boost::shared_ptr<MockAsyncConnection> connection, TokenMap& tokenMap)
{
   expect_true(connection->writeReponseCalled);
   json::JsonRpcResponse jsonRpcResponse;
   const auto result = json::JsonRpcResponse::parse(
       connection->response().body(), &jsonRpcResponse);
   expect_true(result);
   expect_true(jsonRpcResponse.result().getBool());
   if (tokenMap.empty())
   {
      expect_false(jsonRpcResponse.hasField("tokens"));
   }
   else
   {
      expect_true(jsonRpcResponse.hasField("tokens"));
      std::vector<json::Object> tokens;
      Error error = jsonRpcResponse.getField("tokens", &tokens);
      expect_false(error);
      for (const auto& tokenPair : tokenMap)
      {
         const auto& expectedToken = tokenPair.second;
         auto findToken = std::find_if(tokens.begin(),
                                       tokens.end(),
                                       [&tokenPair](json::Object& tokenObject)
                                       {
                                          std::string name =
                                              tokenObject["name"].getString();
                                          return name == tokenPair.second.name;
                                       });
         expect_true(findToken != tokens.end());
         expect_true((*findToken)["name"].getString() == expectedToken.name);
         expect_true((*findToken)["token"].getString() ==
                     expectedToken.identity +
                           "****************************");
         expect_true((*findToken)["permission"].getString() ==
                     (expectedToken.scope.permission == Permission::READ
                           ? "READ"
                           : "WRITE"));
         expect_true((*findToken)["access_level"].getString() ==
                     (expectedToken.scope.accessLevel == AccessLevel::USER
                           ? "USER"
                           : "ADMIN"));
         expect_true((*findToken)["created"].getString() ==
                     date_time::format(expectedToken.created,
                                       date_time::kIso8601Format));
         expect_true((*findToken)["expires"].getString() ==
                     date_time::format(expectedToken.expiry,
                                       date_time::kIso8601Format));
         expect_true((*findToken)["last_used"].getString() ==
                     date_time::format(expectedToken.lastUsed,
                                       date_time::kIso8601Format));
      }
   }
}

void validateRevokeTokenHandlerReponse(
    boost::shared_ptr<MockAsyncConnection> connection,
    const std::vector<std::string>& expectedRevokedTokens,
    const std::vector<std::string>& revokedTokens)
{
   expect_true(connection->writeReponseCalled);
   json::JsonRpcResponse jsonRpcResponse;
   const auto result = json::JsonRpcResponse::parse(
       connection->response().body(), &jsonRpcResponse);
   expect_true(result);
   expect_true(jsonRpcResponse.result().getBool());
   if (expectedRevokedTokens.size() > 0)
   {
      expect_true(jsonRpcResponse.hasField("revoked"));
      std::vector<std::string> revoked;
      Error error = jsonRpcResponse.getField("revoked", &revoked);
      expect_false(error);
      expect_true(revoked.size() == expectedRevokedTokens.size());
      expect_true(revokedTokens.size() == expectedRevokedTokens.size());
      for (const auto& token : expectedRevokedTokens)
      {
         expect_true(std::find(revoked.begin(), revoked.end(), token) !=
                     revoked.end());
         expect_true(std::find(revokedTokens.begin(),
                               revokedTokens.end(),
                               token) != revokedTokens.end());
      }
   }
   else
   {
      expect_false(jsonRpcResponse.hasField("revoked"));
   }
}

} // anonymous namespace

test_context("User Service RPC Tests")
{
   test_that("generateTokenHandler returns an error if params is empty")
   {
      http::Request request;
      request.setBody("{\"method\":\"generateToken\",\"params\":[]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore;
      generateTokenHandler(connection, tokenStore);

      validateErrorResponse(connection, boost::system::errc::invalid_argument);
   }

   test_that("generateTokenHandler returns an error if params is not an object")
   {
      http::Request request;
      request.setBody("{\"method\":\"generateToken\",\"params\":[\"foo\"]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore;
      generateTokenHandler(connection, tokenStore);

      validateErrorResponse(connection, boost::system::errc::invalid_argument);
   }

   test_that("generateTokenHandler returns an error if params object does not "
             "have name field")
   {
      http::Request request;
      request.setBody(
          "{\"method\":\"generateToken\",\"params\":[{\"permission\":\"READ\","
          "\"access_level\":\"USER\",\"duration\":1}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore;
      generateTokenHandler(connection, tokenStore);

      validateErrorResponse(connection, boost::system::errc::invalid_argument);
   }

   test_that("generateTokenHandler returns an error if params object does not "
             "have permission or access_level fields")
   {
      http::Request request;
      request.setBody("{\"method\":\"generateToken\",\"params\":[{\"name\":"
                      "\"foo\", \"duration\": 1}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore;
      generateTokenHandler(connection, tokenStore);

      validateErrorResponse(connection, boost::system::errc::invalid_argument);
   }

   test_that("generateTokenHandler returns an error if params object does not "
             "have duration field")
   {
      http::Request request;
      request.setBody(
          "{\"method\":\"generateToken\",\"params\":[{\"name\":\"foo\","
          "\"permission\":\"READ\",\"access_level\":\"USER\"}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore;
      generateTokenHandler(connection, tokenStore);

      validateErrorResponse(connection, boost::system::errc::invalid_argument);
   }

   test_that("generateTokenHandler returns an error if params object has "
             "invalid scope")
   {
      http::Request request;
      request.setBody(
          "{\"method\":\"generateToken\",\"params\":[{\"name\":\"foo\","
          "\"permission\":\"FOO\",\"access_level\":\"FOO\",\"duration\":1}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore;
      generateTokenHandler(connection, tokenStore);

      expect_true(connection->writeReponseCalled);
      json::JsonRpcResponse response;
      validateErrorResponse(connection, boost::system::errc::invalid_argument);
   }

   test_that("generateTokenHandler returns an error if params object has "
             "invalid duration")
   {
      http::Request request;
      request.setBody("{\"method\":\"generateToken\",\"params\":[{\"name\":"
                      "\"foo\",\"permission\":\"READ\",\"access_level\":"
                      "\"USER\",\"duration\":\"foo\"}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore;
      generateTokenHandler(connection, tokenStore);

      expect_true(connection->writeReponseCalled);
      json::JsonRpcResponse response;
      validateErrorResponse(connection, boost::system::errc::invalid_argument);
   }

   test_that("generateTokenHandler returns an error if token generation fails")
   {
      http::Request request;
      request.setBody("{\"method\":\"generateToken\",\"params\":[{\"name\":"
                      "\"foo\",\"permission\":\"READ\",\"access_level\":"
                      "\"USER\",\"duration\":1}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore(
          [](const std::string& name,
             Scope scope,
             boost::posix_time::ptime expiry,
             const std::string& plainTextToken,
             bool shouldHash,
             bool isEphemeral) -> Result<std::string>
          {
             return Unexpected(systemError(boost::system::errc::protocol_error,
                                           ERROR_LOCATION));
          });

      generateTokenHandler(connection, tokenStore);

      validateErrorResponse(connection, boost::system::errc::protocol_error);
   }

   test_that(
       "generateTokenHandler returns token name if token generation succeeds")
   {
      http::Request request;
      request.setBody("{\"method\":\"generateToken\",\"params\":[{\"name\":"
                      "\"foo\",\"permission\":\"READ\",\"access_level\":"
                      "\"USER\",\"duration\":1}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore;

      generateTokenHandler(connection, tokenStore);

      validateTokenCreatedResponse(connection);
   }

   test_that("generateTokenHandler creates a token with READ permission and USER access level")
   {
      http::Request request;
      request.setBody("{\"method\":\"generateToken\",\"params\":[{\"name\":"
                      "\"foo\",\"permission\":\"READ\",\"access_level\":"
                      "\"USER\",\"duration\":1}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore(
          [](const std::string& name,
             Scope scope,
             boost::posix_time::ptime expiry,
             const std::string& plainTextToken,
             bool shouldHash,
             bool isEphemeral) -> Result<std::string>
          {
             expect_true(scope.permission == Permission::READ);
             expect_true(scope.accessLevel == AccessLevel::USER);
             return plainTextToken;
          });

      generateTokenHandler(connection, tokenStore);

      validateTokenCreatedResponse(connection);
   }

   test_that("generateTokenHandler creates a token with WRITE permission and ADMIN access level")
   {
      http::Request request;
      request.setBody("{\"method\":\"generateToken\",\"params\":[{\"name\":"
                      "\"foo\",\"permission\":\"WRITE\",\"access_level\":"
                      "\"ADMIN\",\"duration\":1}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore(
          [](const std::string& name,
             Scope scope,
             boost::posix_time::ptime expiry,
             const std::string& plainTextToken,
             bool shouldHash,
             bool isEphemeral) -> Result<std::string>
          {
             expect_true(scope.permission == Permission::WRITE);
             expect_true(scope.accessLevel == AccessLevel::ADMIN);
             return plainTextToken;
          });

      generateTokenHandler(connection, tokenStore);

      validateTokenCreatedResponse(connection);
   }

   test_that("generateTokenHandler creates a token with no expiry if the "
             "duration requested is -1")
   {
      http::Request request;
      request.setBody("{\"method\":\"generateToken\",\"params\":[{\"name\":"
                      "\"foo\",\"permission\":\"READ\",\"access_level\":"
                      "\"USER\",\"duration\":-1}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore(
          [](const std::string& name,
             Scope scope,
             boost::posix_time::ptime expiry,
             const std::string& plainTextToken,
             bool shouldHash,
             bool isEphemeral) -> Result<std::string>
          {
             expect_true(expiry.is_not_a_date_time());
             return plainTextToken;
          });

      generateTokenHandler(connection, tokenStore);

      validateTokenCreatedResponse(connection);
   }

   test_that("generateTokenHandler creates an unhashed ephemeral token")
   {
      // http::Request request;
      // request.setBody("{\"method\":\"generateToken\",\"params\":[{\"name\":"
      //                 "\"foo\",\"permission\":\"READ\",\"access_level\":"
      //                 "\"USER\",\"duration\":1,\"should_hash\":false,"
      //                 "\"is_ephemeral\":true}]}");
      // auto connection = boost::make_shared<MockAsyncConnection>(request);
      // MockTokenStore tokenStore(
      //     [](const std::string& name,
      //        Scope scope,
      //        boost::posix_time::ptime expiry,
      //        const std::string& plainTextToken,
      //        bool shouldHash,
      //        bool isEphemeral) -> Result<std::string>
      //     {
      //        expect_false(shouldHash);
      //        expect_true(isEphemeral);
      //        return plainTextToken;
      //     });

      // generateTokenHandler(connection, tokenStore);

      // validateTokenCreatedResponse(connection);
   }

   test_that("listTokensHandler returns empty result if there are no tokens")
   {
      http::Request request;
      request.setBody("{\"method\":\"listTokens\",\"params\":[]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore;

      listTokensHandler(connection, tokenStore);

      validateListTokensReponse(connection, tokenStore.tokenMap_);
   }

   test_that("listTokensHandler returns tokens")
   {
      http::Request request;
      request.setBody("{\"method\":\"listTokens\",\"params\":[]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore;
      tokenStore.tokenMap_["foo"] =
          Token{"foo",
                "foo",
                "foo",
                "",
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                {Permission::READ, AccessLevel::USER},
                false,
                false};

      tokenStore.tokenMap_["foo2"] =
          Token{"foo2",
                "foo2",
                "foo2",
                "",
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                {Permission::WRITE, AccessLevel::ADMIN},
                false,
                false};

      listTokensHandler(connection, tokenStore);

      validateListTokensReponse(connection, tokenStore.tokenMap_);
   }

   test_that("listTokensHandler returns ephemeral tokens")
   {
      http::Request request;
      request.setBody("{\"method\":\"listTokens\",\"params\":[]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore;
      tokenStore.tokenMap_["foo"] =
          Token{"foo",
                "foo",
                "foo",
                "",
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                {Permission::READ, AccessLevel::USER},
                false,
                false};

      tokenStore.tokenMap_["foo2"] =
          Token{"foo2",
                "foo2",
                "foo2",
                "",
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                {Permission::WRITE, AccessLevel::ADMIN},
                false,
                true};

      listTokensHandler(connection, tokenStore);

      validateListTokensReponse(connection, tokenStore.tokenMap_);
   }

   test_that("revokeTokenHandler returns an error if params array contains "
             "invalid object")
   {
      http::Request request;
      request.setBody(
          "{\"method\":\"revokeToken\",\"params\":[{\"foo\":\"bar\"}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      MockTokenStore tokenStore;

      revokeTokenHandler(connection, tokenStore);

      validateErrorResponse(connection, boost::system::errc::invalid_argument);
   }

   test_that("revokeTokenHandler revokes all tokens if params is empty")
   {
      http::Request request;
      request.setBody("{\"method\":\"revokeToken\",\"params\":[]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      std::vector<std::string> revokedTokens;
      MockTokenStore tokenStore(
          defaultAddValidTokenHandler,
          [&revokedTokens](const std::string& name) -> bool
          {
             revokedTokens.push_back(name);
             return true;
          });

      tokenStore.tokenMap_["foo"] =
          Token{"foo",
                "foo",
                "foo",
                "",
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                {Permission::READ, AccessLevel::USER},
                false,
                false};

      tokenStore.tokenMap_["foo2"] =
          Token{"foo2",
                "foo2",
                "foo2",
                "",
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                {Permission::WRITE, AccessLevel::ADMIN},
                false,
                false};

      revokeTokenHandler(connection, tokenStore);

      const std::vector<std::string> expectedRevokedTokens{"foo", "foo2"};
      validateRevokeTokenHandlerReponse(
          connection, expectedRevokedTokens, revokedTokens);
   }

   test_that(
       "revokeTokenHandler revokes the token if params contains a valid object")
   {
      http::Request request;
      request.setBody(
          "{\"method\":\"revokeToken\",\"params\":[{\"name\":\"foo\"}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      std::vector<std::string> revokedTokens;
      MockTokenStore tokenStore(
          defaultAddValidTokenHandler,
          [&revokedTokens](const std::string& name) -> bool
          {
             revokedTokens.push_back(name);
             return true;
          });

      tokenStore.tokenMap_["foo"] =
          Token{"foo",
                "foo",
                "foo",
                "",
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                {Permission::READ, AccessLevel::USER},
                false,
                false};

      tokenStore.tokenMap_["foo2"] =
          Token{"foo2",
                "foo2",
                "foo2",
                "",
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                {Permission::WRITE, AccessLevel::ADMIN},
                false,
                false};

      revokeTokenHandler(connection, tokenStore);

      const std::vector<std::string> expectedRevokedTokens{"foo"};
      validateRevokeTokenHandlerReponse(
          connection, expectedRevokedTokens, revokedTokens);
   }

   test_that("revokeTokenHandler returns empty result if no tokens match")
   {
      http::Request request;
      request.setBody(
          "{\"method\":\"revokeToken\",\"params\":[{\"name\":\"foo\"}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      std::vector<std::string> revokedTokens;
      MockTokenStore tokenStore(
          defaultAddValidTokenHandler,
          [&revokedTokens](const std::string& name) -> bool { return false; });

      tokenStore.tokenMap_["foo2"] =
          Token{"foo2",
                "foo2",
                "foo2",
                "",
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                {Permission::WRITE, AccessLevel::ADMIN},
                false,
                false};

      revokeTokenHandler(connection, tokenStore);

      const std::vector<std::string> expectedRevokedTokens{};
      validateRevokeTokenHandlerReponse(
          connection, expectedRevokedTokens, revokedTokens);
   }

   test_that("revokeTokenHandler return empty result if there are no tokens")
   {
      http::Request request;
      request.setBody("{\"method\":\"revokeToken\",\"params\":[]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      std::vector<std::string> revokedTokens;
      MockTokenStore tokenStore(
          defaultAddValidTokenHandler,
          [&revokedTokens](const std::string& name) -> bool
          {
             revokedTokens.push_back(name);
             return true;
          });

      revokeTokenHandler(connection, tokenStore);

      const std::vector<std::string> expectedRevokedTokens{};
      validateRevokeTokenHandlerReponse(
          connection, expectedRevokedTokens, revokedTokens);
   }

   test_that("revokeTokenHandler does not revoke ephemeral tokens")
   {
      http::Request request;
      request.setBody("{\"method\":\"revokeToken\",\"params\":[]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      std::vector<std::string> revokedTokens;
      MockTokenStore tokenStore(
          defaultAddValidTokenHandler,
          [&revokedTokens](const std::string& name) -> bool
          {
             revokedTokens.push_back(name);
             return true;
          });

      tokenStore.tokenMap_["foo"] =
          Token{"foo",
                "foo",
                "foo",
                "",
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                {Permission::READ, AccessLevel::USER},
                false,
                true};

      tokenStore.tokenMap_["foo2"] =
          Token{"foo2",
                "foo2",
                "foo2",
                "",
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                {Permission::WRITE, AccessLevel::ADMIN},
                false,
                false};

      revokeTokenHandler(connection, tokenStore);

      const std::vector<std::string> expectedRevokedTokens{"foo2"};
      validateRevokeTokenHandlerReponse(
          connection, expectedRevokedTokens, revokedTokens);
   }

   test_that("revokeTokenHandler returns an error if attempting to revoke an ephemeral token")
   {
      http::Request request;
      request.setBody(
          "{\"method\":\"revokeToken\",\"params\":[{\"name\":\"foo\"}]}");
      auto connection = boost::make_shared<MockAsyncConnection>(request);
      std::vector<std::string> revokedTokens;
      MockTokenStore tokenStore(
          defaultAddValidTokenHandler,
          [&revokedTokens](const std::string& name) -> bool
          {
             revokedTokens.push_back(name);
             return true;
          });

      tokenStore.tokenMap_["foo"] =
          Token{"foo",
                "foo",
                "foo",
                "",
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                {Permission::READ, AccessLevel::USER},
                false,
                true};

      tokenStore.tokenMap_["foo2"] =
          Token{"foo2",
                "foo2",
                "foo2",
                "",
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                boost::posix_time::second_clock::universal_time(),
                {Permission::WRITE, AccessLevel::ADMIN},
                false,
                false};

      revokeTokenHandler(connection, tokenStore);

      validateErrorResponse(connection, boost::system::errc::invalid_argument);
   }
}

} // namespace user_service
} // namespace server
} // namespace rstudio