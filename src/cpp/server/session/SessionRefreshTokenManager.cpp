/*
 * SessionRefreshTokenManager.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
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

#include <server/session/SessionRefreshTokenManager.hpp>

#include <core/Database.hpp>
#include <core/DateTime.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/http/Cookie.hpp>
#include <core/system/System.hpp>
#include <shared_core/SafeConvert.hpp>

#include <server_core/http/SecureCookie.hpp>
#include <server_core/ServerDatabase.hpp>

#include <server/auth/api/AuthTokenStore.hpp>
#include <server/session/ServerSessionRpc.hpp>

#define kTokenStatusActive "active"
#define kTokenStatusRevoked "revoked"

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace boost::posix_time;

namespace rstudio::server::session::rpc_refresh {

struct RefreshTokenExchangeRequest
{
   bool shouldFail; // Debug test flag to request that the exchange should fail. Remove before release
   std::string refreshToken;
};

SessionRefreshTokenManager::SessionRefreshTokenManager(DatabaseConnectionFactory getConnection)
    : refreshTokenStore_(getConnection)
{
}

Result<RefreshToken> SessionRefreshTokenManager::allocateToken(
   const std::string& username, 
   const std::string& jobUuid, 
   const boost::optional<std::string>& sessionId,
   const boost::posix_time::ptime& expiry)
{  
   return refreshTokenStore_.allocateToken(username, jobUuid, sessionId, expiry);
}

http::Cookie SessionRefreshTokenManager::createRpcCookie(const std::string& username,
                                              const boost::posix_time::time_duration& validDuration)
{
   http::Cookie rpcCookie = http::secure_cookie::createSecureCookie(
       kUserIdCookie, username, http::Request(), validDuration, boost::none);
   
   // createSecureCookeie does not set the expiry, so we set it here
   rpcCookie.setExpires(validDuration);

   return rpcCookie;
}

core::Result<RefreshToken>
SessionRefreshTokenManager::recordTokenForID(const RefreshToken& token,
                                             const core::http::Cookie& rpcCookie)
{
   return refreshTokenStore_.associateWithId(token, rpcCookie);
}

Result<RefreshToken> SessionRefreshTokenManager::createTokenForSession(
   const std::string& username,
   const std::string& jobUuid, 
   const boost::optional<std::string>& sessionId,
   ptime expiry)
{
   http::Cookie rpcCookie = createRpcCookie(username);
   auto plainTextToken = allocateToken(username, jobUuid, sessionId, expiry);
   if (!plainTextToken)
      return Unexpected(plainTextToken.error());

   return recordTokenForID(plainTextToken.value(), rpcCookie);
}

core::Result<RefreshToken> SessionRefreshTokenManager::getActiveTokenForSession(const std::string& sessionId)
{
   return refreshTokenStore_.getTokenForSessionId(sessionId);
}

core::Result<bool> SessionRefreshTokenManager::isTokenRevoked(const std::string& refreshTokenKey)
{
   return false;
}

core::Result<bool> SessionRefreshTokenManager::deleteTokensForJobUuid(const std::string& jobUuid)
{
   Error error = refreshTokenStore_.deleteTokensForJobUuid(jobUuid);
   if (error)
      return Unexpected(error);

   return true;
}

core::Result<RefreshToken> SessionRefreshTokenManager::rotateToken(const std::string& tokenString)
{
   auto tokenResult = refreshTokenStore_.getTokenForKey(tokenString);
   if (!tokenResult)
      return tokenResult;

   Error error = refreshTokenStore_.revokeToken(tokenString);
   if (error)
      return Unexpected(error);

   // create RPC Cookie
   http::Cookie rpcCookie = createRpcCookie(tokenResult.value().username);

   auto plainTextToken = allocateToken(tokenResult.value().username, tokenResult.value().jobUuid, tokenResult.value().sessionId);
   if (!plainTextToken)
      return Unexpected(plainTextToken.error());
   
   auto result = recordTokenForID(plainTextToken.value(), rpcCookie);
   if (!result)
      return Unexpected(result.error());
  
   // return plain text token so it can be sent to the session
   return plainTextToken.value();
}

SessionRefreshTokenManager& sessionRefreshTokenManager()
{
   static const auto getConnection = []()
   { return server_core::database::getConnection(); };
   static SessionRefreshTokenManager manager(getConnection);
   return manager;
}

Result<RefreshTokenExchangeRequest> parseTokenRequestParams(
   json::JsonRpcRequest& rpcRequest)
{
   RefreshTokenExchangeRequest params;
   if (rpcRequest.kwparams.getSize() > 0)
   {
      if (rpcRequest.kwparams.hasMember("shouldFail"))
      {
         if (!rpcRequest.kwparams["shouldFail"].isBool())
         {
            const auto error = systemError(boost::system::errc::protocol_error,
                                "Invalid 'scope' parameter: must be string", ERROR_LOCATION);
            return Unexpected(error);
         }
         params.shouldFail = rpcRequest.kwparams["shouldFail"].getBool();
      }

      if (rpcRequest.kwparams.hasMember("refresh_token"))
      {
         if (!rpcRequest.kwparams["refresh_token"].isString())
         {
            const auto error = systemError(boost::system::errc::protocol_error,
                                "Invalid 'force_refresh' parameter: must be boolean",
                                ERROR_LOCATION);
            return Unexpected(error);
         }
         params.refreshToken = rpcRequest.kwparams["refresh_token"].getString();
      }
   }  

   return params;
}

void handleExchangeRefreshToken(const std::string& username,
                         const http::Request& request,
                         http::Response* pResponse)
{
   const std::string& body = request.body();
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse OAuth token RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   const auto paramsResult = parseTokenRequestParams(rpcRequest);
   if (!paramsResult)
   {
      error = paramsResult.error();
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }
   const RefreshTokenExchangeRequest& params = paramsResult.value();

   // @todo add more robust checks like locked user, if RPC Cookie belongs to user, if token is revoked, etc.

   if (params.shouldFail)
   {
      error = Error("Failed because reasons", 1, ERROR_LOCATION);
      error.addProperty("user", username);
      error.addOrUpdateProperty("description",
                                "Failed to exchange Token for RPC Cookie: failure requested");
      json::setJsonRpcError(error, pResponse, true);
      return;
   }

   auto hashedToken = AuthTokenStore::hashToken(params.refreshToken);
   if (!hashedToken)
   {
      error = Error("Failed to rotate token", boost::system::errc::state_not_recoverable, ERROR_LOCATION);
      error.addProperty("user", username);
      error.addOrUpdateProperty("description",
                                "Failed to exchange Token for RPC Cookie");
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(hashedToken.error());
      return;
   }

   auto rotatedToken = sessionRefreshTokenManager().rotateToken(hashedToken.value());
   if (!rotatedToken)
   {
      error = Error("Failed to rotate token", boost::system::errc::state_not_recoverable, ERROR_LOCATION);
      error.addProperty("user", username);
      error.addOrUpdateProperty("description",
                                "Failed to exchange Token for RPC Cookie");
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(rotatedToken.error());
      return;
   }

   const RefreshToken& token = rotatedToken.value();

   json::JsonRpcResponse response;
   response.setResult(true);
   const http::Cookie cookie = http::secure_cookie::createSecureCookie(
       kUserIdCookie, username, http::Request(), boost::posix_time::hours(1), boost::none);

   response.setField("refresh_token", token.plainTextToken);
   response.setField("rpc_cookie", cookie.cookieHeaderValue());
   json::setJsonRpcResponse(response, pResponse);
}

core::Error initialize()
{
   auto exchangeRefreshToken = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleExchangeRefreshToken(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   session_rpc::addHttpProxyHandler("/rpc_refresh", exchangeRefreshToken);

   return Success();
}

} // namespace rstudio::server::session::rpc_refresh
