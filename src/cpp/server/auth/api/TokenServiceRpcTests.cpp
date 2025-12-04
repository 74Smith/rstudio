/*
 * TokenServiceRpcTests.cpp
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

#include <boost/optional.hpp>

#include <shared_core/DateTime.hpp>

#include <core/json/JsonRpc.hpp>

#include "TokenServiceRpc.hpp"

#include "../test_mocks/MockAsyncConnection.hpp"

using namespace rstudio::core;
using namespace rstudio::server::test_mocks;

namespace rstudio {
namespace server {
namespace auth {
namespace api {

namespace {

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

   virtual bool validateRequest(const core::http::Request& request,
                                const ApiTokenType apiTokenType = ApiTokenType::USER_SERVICE) override
   {
      return true;
   }

   virtual bool validateApiRequest(const core::http::Request& request,
                                   const std::string& username,
                                   const Permission perm,
                                   const AccessLevel accessLevel,
                                   bool impersonate,
                                   bool requireUser,
                                   std::string* pTokenName,
                                   std::string* pRequestName) override
   {
      return true;
   }

   virtual bool validateStoredToken(const std::string& plainTextToken, const bool checkUnhashedKeys, Token* pToken) override
   {
      return false;
   }

   virtual Result<std::string> addValidToken(const std::string& name,
                              Scope scope,
                              boost::posix_time::ptime expiry,
                              const std::string& plainTextToken = std::string(),
                              bool shouldHash = true,
                              bool isEphemeral = false,
                              const std::string& filePath = std::string(),
                              const ApiTokenType apiTokenType = ApiTokenType::USER_SERVICE,
                              const std::string& username = std::string(),
                              const std::string& tokenHash = std::string()) override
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
   EXPECT_TRUE(connection->writeReponseCalled);
   json::JsonRpcResponse jsonRpcResponse;
   const auto result = json::JsonRpcResponse::parse(
       connection->response().body(), &jsonRpcResponse);
   EXPECT_TRUE(result);
   EXPECT_TRUE(jsonRpcResponse.error().isObject());
   auto errorObject = jsonRpcResponse.error().getObject();
   EXPECT_TRUE(errorObject["code"].getInt() == json::errc::ExecutionError);
   EXPECT_TRUE(errorObject.hasMember("error"));
   EXPECT_TRUE(errorObject["error"].isObject());
   auto systemErrorObject = errorObject["error"].getObject();
   EXPECT_TRUE(systemErrorObject.hasMember("code"));
   EXPECT_TRUE(systemErrorObject["code"].getInt() == expectedError);
}

void validateTokenCreatedResponse(
    boost::shared_ptr<MockAsyncConnection> connection)
{
   EXPECT_TRUE(connection->writeReponseCalled);
   json::JsonRpcResponse jsonRpcResponse;
   const auto result = json::JsonRpcResponse::parse(
       connection->response().body(), &jsonRpcResponse);
   EXPECT_TRUE(result);
   EXPECT_TRUE(jsonRpcResponse.result().getBool());
   EXPECT_TRUE(jsonRpcResponse.hasField("token"));
   std::string token;
   Error error = jsonRpcResponse.getField("token", &token);
   EXPECT_FALSE(error);
}

void validateListTokensReponse(
    boost::shared_ptr<MockAsyncConnection> connection, TokenMap& tokenMap)
{
   EXPECT_TRUE(connection->writeReponseCalled);
   json::JsonRpcResponse jsonRpcResponse;
   const auto result = json::JsonRpcResponse::parse(
       connection->response().body(), &jsonRpcResponse);
   EXPECT_TRUE(result);
   EXPECT_TRUE(jsonRpcResponse.result().getBool());
   if (tokenMap.empty())
   {
      EXPECT_FALSE(jsonRpcResponse.hasField("tokens"));
   }
   else
   {
      EXPECT_TRUE(jsonRpcResponse.hasField("tokens"));
      std::vector<json::Object> tokens;
      Error error = jsonRpcResponse.getField("tokens", &tokens);
      EXPECT_FALSE(error);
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
         EXPECT_TRUE(findToken != tokens.end());
         EXPECT_TRUE((*findToken)["name"].getString() == expectedToken.name);
         EXPECT_TRUE((*findToken)["token"].getString() ==
                   expectedToken.identity +
                         "****************************");
         EXPECT_TRUE((*findToken)["permission"].getString() ==
                   (expectedToken.scope.permission == Permission::READ
                         ? "READ"
                         : "WRITE"));
         EXPECT_TRUE((*findToken)["access_level"].getString() ==
                   (expectedToken.scope.accessLevel == AccessLevel::USER
                         ? "USER"
                         : "ADMIN"));
         EXPECT_TRUE((*findToken)["created"].getString() ==
                   date_time::format(expectedToken.created,
                                     date_time::kIso8601Format));
         EXPECT_TRUE((*findToken)["expires"].getString() ==
                   date_time::format(expectedToken.expiry,
                                     date_time::kIso8601Format));
         EXPECT_TRUE((*findToken)["last_used"].getString() ==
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
   EXPECT_TRUE(connection->writeReponseCalled);
   json::JsonRpcResponse jsonRpcResponse;
   const auto result = json::JsonRpcResponse::parse(
       connection->response().body(), &jsonRpcResponse);
   EXPECT_TRUE(result);
   EXPECT_TRUE(jsonRpcResponse.result().getBool());
   if (expectedRevokedTokens.size() > 0)
   {
      EXPECT_TRUE(jsonRpcResponse.hasField("revoked"));
      std::vector<std::string> revoked;
      Error error = jsonRpcResponse.getField("revoked", &revoked);
      EXPECT_FALSE(error);
      EXPECT_TRUE(revoked.size() == expectedRevokedTokens.size());
      EXPECT_TRUE(revokedTokens.size() == expectedRevokedTokens.size());
      for (const auto& token : expectedRevokedTokens)
      {
         EXPECT_TRUE(std::find(revoked.begin(), revoked.end(), token) !=
                   revoked.end());
         EXPECT_TRUE(std::find(revokedTokens.begin(),
                             revokedTokens.end(),
                             token) != revokedTokens.end());
      }
   }
   else
   {
      EXPECT_FALSE(jsonRpcResponse.hasField("revoked"));
   }
}

} // anonymous namespace

TEST(TokenServiceRpcTest, GenerateTokenHandlerReturnsErrorIfParamsIsEmpty)
{
   http::Request request;
   request.setBody("{\"method\":\"generateToken\",\"params\":[]}");
   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockTokenStore tokenStore;
   generateTokenHandler(connection, tokenStore);

   validateErrorResponse(connection, boost::system::errc::invalid_argument);
}

TEST(TokenServiceRpcTest, GenerateTokenHandlerReturnsErrorIfParamsIsNotObject)
{
   http::Request request;
   request.setBody("{\"method\":\"generateToken\",\"params\":[\"foo\"]}");
   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockTokenStore tokenStore;
   generateTokenHandler(connection, tokenStore);

   validateErrorResponse(connection, boost::system::errc::invalid_argument);
}

TEST(TokenServiceRpcTest, GenerateTokenHandlerReturnsErrorIfNoNameField)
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

TEST(TokenServiceRpcTest, GenerateTokenHandlerReturnsErrorIfNoPermissionOrAccessLevel)
{
   http::Request request;
   request.setBody("{\"method\":\"generateToken\",\"params\":[{\"name\":"
                  "\"foo\", \"duration\": 1}]}");
   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockTokenStore tokenStore;
   generateTokenHandler(connection, tokenStore);

   validateErrorResponse(connection, boost::system::errc::invalid_argument);
}

TEST(TokenServiceRpcTest, GenerateTokenHandlerReturnsErrorIfNoDurationField)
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

TEST(TokenServiceRpcTest, GenerateTokenHandlerReturnsErrorIfInvalidScope)
{
   http::Request request;
   request.setBody(
       "{\"method\":\"generateToken\",\"params\":[{\"name\":\"foo\","
       "\"permission\":\"FOO\",\"access_level\":\"FOO\",\"duration\":1}]}");
   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockTokenStore tokenStore;
   generateTokenHandler(connection, tokenStore);

   EXPECT_TRUE(connection->writeReponseCalled);
   json::JsonRpcResponse response;
   validateErrorResponse(connection, boost::system::errc::invalid_argument);
}

TEST(TokenServiceRpcTest, GenerateTokenHandlerReturnsErrorIfInvalidDuration)
{
   http::Request request;
   request.setBody("{\"method\":\"generateToken\",\"params\":[{\"name\":"
                  "\"foo\",\"permission\":\"READ\",\"access_level\":"
                  "\"USER\",\"duration\":\"foo\"}]}");
   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockTokenStore tokenStore;
   generateTokenHandler(connection, tokenStore);

   EXPECT_TRUE(connection->writeReponseCalled);
   json::JsonRpcResponse response;
   validateErrorResponse(connection, boost::system::errc::invalid_argument);
}

TEST(TokenServiceRpcTest, GenerateTokenHandlerReturnsErrorIfTokenGenerationFails)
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

TEST(TokenServiceRpcTest, GenerateTokenHandlerReturnsTokenNameIfSucceeds)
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

TEST(TokenServiceRpcTest, GenerateTokenHandlerCreatesTokenWithReadPermAndUserAccess)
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
          EXPECT_TRUE(scope.permission == Permission::READ);
          EXPECT_TRUE(scope.accessLevel == AccessLevel::USER);
          return plainTextToken;
       });

   generateTokenHandler(connection, tokenStore);

   validateTokenCreatedResponse(connection);
}

TEST(TokenServiceRpcTest, GenerateTokenHandlerCreatesTokenWithWritePermAndAdminAccess)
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
          EXPECT_TRUE(scope.permission == Permission::WRITE);
          EXPECT_TRUE(scope.accessLevel == AccessLevel::ADMIN);
          return plainTextToken;
       });

   generateTokenHandler(connection, tokenStore);

   validateTokenCreatedResponse(connection);
}

TEST(TokenServiceRpcTest, GenerateTokenHandlerCreatesTokenWithNoExpiryIfDurationMinusOne)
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
          EXPECT_TRUE(expiry.is_not_a_date_time());
          return plainTextToken;
       });

   generateTokenHandler(connection, tokenStore);

   validateTokenCreatedResponse(connection);
}

TEST(TokenServiceRpcTest, ListTokensHandlerReturnsEmptyResultIfNoTokens)
{
   http::Request request;
   request.setBody("{\"method\":\"listTokens\",\"params\":[]}");
   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockTokenStore tokenStore;

   listTokensHandler(connection, tokenStore);

   validateListTokensReponse(connection, tokenStore.tokenMap_);
}

TEST(TokenServiceRpcTest, ListTokensHandlerReturnsTokens)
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

TEST(TokenServiceRpcTest, ListTokensHandlerReturnsEphemeralTokens)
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

TEST(TokenServiceRpcTest, RevokeTokenHandlerReturnsErrorIfInvalidObject)
{
   http::Request request;
   request.setBody(
       "{\"method\":\"revokeToken\",\"params\":[{\"foo\":\"bar\"}]}");
   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockTokenStore tokenStore;

   revokeTokenHandler(connection, tokenStore);

   validateErrorResponse(connection, boost::system::errc::invalid_argument);
}

TEST(TokenServiceRpcTest, RevokeTokenHandlerRevokesAllTokensIfParamsEmpty)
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

TEST(TokenServiceRpcTest, RevokeTokenHandlerRevokesTokenWithValidObject)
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

TEST(TokenServiceRpcTest, RevokeTokenHandlerReturnsEmptyResultIfNoMatch)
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

TEST(TokenServiceRpcTest, RevokeTokenHandlerReturnsEmptyResultIfNoTokens)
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

TEST(TokenServiceRpcTest, RevokeTokenHandlerDoesNotRevokeEphemeralTokens)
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

TEST(TokenServiceRpcTest, RevokeTokenHandlerReturnsErrorIfRevokingEphemeralToken)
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

} // namespace api
} // namespace auth
} // namespace server
} // namespace rstudio