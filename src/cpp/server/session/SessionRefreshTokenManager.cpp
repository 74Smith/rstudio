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
#include <core/PeriodicCommand.hpp>
#include <core/StringUtils.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/http/Cookie.hpp>
#include <core/system/System.hpp>

#include <shared_core/SafeConvert.hpp>
#include <server_core/ServerDatabase.hpp>
#include <server_core/http/SecureCookie.hpp>

#include <server/ServerScheduler.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/auth/api/AuthTokenStore.hpp>
#include <server/session/ServerSessionRpc.hpp>

#define kTokenStatusActive "active"
#define kTokenStatusRevoked "revoked"

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace boost::posix_time;

namespace rstudio::server::session::rpc_refresh {

const int kDefaultStatsMonitorMinutes = 10;

struct RefreshTokenExchangeRequest
{
   std::string refreshToken;
};

SessionRefreshTokenManager::SessionRefreshTokenManager(DatabaseConnectionFactory getConnection)
    : refreshTokenStore_(getConnection),
      statsMonitorInitialized_(false),
      statsMonitorMinutes_(kDefaultStatsMonitorMinutes)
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

http::Cookie SessionRefreshTokenManager::createRpcCookie(
   const std::string& username, 
   const std::string& uuid,
   const boost::posix_time::time_duration& validDuration)
{
   http::Cookie rpcCookie = http::secure_cookie::createSecureRpcCookie(
       kUserIdCookie, username, uuid, validDuration);
   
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
   http::Cookie rpcCookie = createRpcCookie(username, jobUuid);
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

core::Result<bool> SessionRefreshTokenManager::deleteUserTokens(const std::string& username)
{
   Error error = refreshTokenStore_.deleteUserTokens(username);
   if (error)
      return Unexpected(error);

   return true;
}

void SessionRefreshTokenManager::clearCookieCache()
{
   refreshTokenStore_.clearCookieCache();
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
   http::Cookie rpcCookie = createRpcCookie(tokenResult.value().username, tokenResult.value().jobUuid);

   auto plainTextToken = allocateToken(tokenResult.value().username, tokenResult.value().jobUuid, tokenResult.value().sessionId);
   if (!plainTextToken)
      return Unexpected(plainTextToken.error());
   
   auto result = recordTokenForID(plainTextToken.value(), rpcCookie);
   if (!result)
      return Unexpected(result.error());
  
   // return plain text token so it can be sent to the session
   return plainTextToken.value();
}

core::Result<bool> SessionRefreshTokenManager::isCookieInStore(const std::string& cookieString)
{
   auto cookieHash = AuthTokenStore::hashToken(cookieString);
   if (!cookieHash)
      return Unexpected(cookieHash.error());
   
   return refreshTokenStore_.isCookieHashInStore(cookieHash.value());
}

core::Error SessionRefreshTokenManager::initialize()
{
   // Cleanup invalid tokens and cookies on startup
   // If this fails, just log error and continue as failure can be
   // expected in load balanced environments
   Error error = refreshTokenStore_.cleanupInvalidTokensAndCookies();
   if (error)
      LOG_DEBUG_MESSAGE("Error initializing RefreshTokenStore: " + error.getMessage());
   
   initStatsMonitor();
   return Success();
}

void SessionRefreshTokenManager::initStatsMonitor()
{
   if (!statsMonitorInitialized_ && statsMonitorMinutes_ > 0) {
      statsMonitorInitialized_ = true;
      

      scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(
      new PeriodicCommand(boost::posix_time::minutes(statsMonitorMinutes_),
                          []() -> bool {
                               return sessionRefreshTokenManager().logCacheStatsMonitor();
                          },
                          true)));
   }
}

bool SessionRefreshTokenManager::logCacheStatsMonitor()
{
   auto stats = refreshTokenStore_.getCacheStatsSnapshot(true);
   
   if (stats.cacheHits > 0 || stats.cacheMisses > 0) {
      long totalRequests = stats.cacheHits + stats.cacheMisses;
      double hitRate = totalRequests > 0 ? 
                      static_cast<double>(stats.cacheHits) / totalRequests * 100.0 : 0.0;
      
      double avgQueryTimeMs = stats.cacheMisses > 0 ? 
                             static_cast<double>(stats.totalQueryTimeMs) / stats.cacheMisses : 0.0;
      
      LOG_DEBUG_MESSAGE(std::string("RefreshTokenStore cache stats - ") +
                      "cache size: " + std::to_string(stats.cacheSize) +
                      ", hits: " + std::to_string(stats.cacheHits) + 
                      ", misses: " + std::to_string(stats.cacheMisses) +
                      ", hit rate: " + core::string_utils::formatDouble(hitRate, 1) + "%" +
                      ", avg missed query time: " + core::string_utils::formatDouble(avgQueryTimeMs, 2) + "ms");
   } else {
      LOG_DEBUG_MESSAGE(std::string("RefreshTokenStore cache stats - no activity for: ") +
                        std::to_string(statsMonitorMinutes_) + " minutes" +
                        ", cache size: " + std::to_string(stats.cacheSize));
   }
   
   return true; // Continue monitoring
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
   const http::Cookie cookie = sessionRefreshTokenManager().createRpcCookie(
       username, token.jobUuid);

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

   if (getServerBoolOption(kAuthRefreshTokens))
      session_rpc::addHttpProxyHandler("/rpc_refresh", exchangeRefreshToken);

   Error error = sessionRefreshTokenManager().initialize();
   if (error)
   {
      error.addOrUpdateProperty("description", "Failed to initialize SessionRefreshTokenManager");
      LOG_ERROR(error);
   }   

   return Success();
}

} // namespace rstudio::server::session::rpc_refresh
