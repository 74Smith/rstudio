/*
 * RefreshTokenStore.cpp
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

#include <server/session/RefreshTokenStore.hpp>
#include <server/session/RpcCookie.hpp>

#include <core/Database.hpp>
#include <core/DateTime.hpp>
#include <core/system/Crypto.hpp>

#include <shared_core/system/Crypto.hpp>
#include <server_core/ServerDatabase.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/api/AuthTokenStore.hpp>
#include <server/DBSessionStoragePolicy.hpp>

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace boost::posix_time;

namespace rstudio {
namespace server {
namespace session {
namespace rpc_refresh {

// RPC Cookie cache size should attempt to balance the following considerations:
// 1) It shouldn't become prohibitively large in memory usage
// 2) It should be large enough to hold the majority of active RPC cookies to avoid
//    frequent database lookups. Special consideration for Load Testing with 5000 users.
// Note that this is a max size it can grow to, not a pre-allocated size.
const int kRpcCookieCacheMaxSize = 10000;

// LRU Cache is a key:value map. We don't need the value since we use the cache
// Just to quickly check key existence. We could re-implement LruCache to be a set,
// but for virtually zero speed gains, so we can just use a value placeholder instead
const int kNotUsed = 1;

RefreshTokenStore::RefreshTokenStore(DatabaseConnectionFactory getConnection)
    : getConnection_(getConnection),
      rpcCookieCache_(kRpcCookieCacheMaxSize)
{
   stats_.reset();
}

Result<RefreshToken> RefreshTokenStore::allocateToken(
   const std::string& username,
   const std::string& jobUuid, 
   const boost::optional<std::string>& sessionId,
   const boost::posix_time::ptime& expiresAt)
{
   auto tokenResult = AuthTokenStore::generateToken();
   if (!tokenResult)
      return Unexpected(tokenResult.error());

   auto hashResult = AuthTokenStore::hashToken(tokenResult.value());
   if (!tokenResult)
      return Unexpected(hashResult.error());

   RefreshToken token;
   token.plainTextToken = tokenResult.value();
   token.refreshTokenKey = hashResult.value();
   token.identity = AuthTokenStore::getTokenIdentity(token.refreshTokenKey);
   token.username = username;
   token.jobUuid = jobUuid;
   token.sessionId = sessionId;
   token.expiresAt = expiresAt;
   token.createdAt = second_clock::universal_time();
   token.tokenStatus = kRefreshTokenActive;

   return token;
}

Result<RefreshToken> RefreshTokenStore::associateWithId(
   const RefreshToken& token, const http::Cookie& rpcCookie)
{
   const auto connection = getConnection_();
   if (!connection)
      return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION));
   
                        // Ensure we have userId set in the token
   int userId;
   if (!token.userId.has_value())
   {
      auto idResult = auth::handler::getUserId(token.username, connection);
      if (!idResult)
         return Unexpected(idResult.error());
      
      userId = idResult.value();
   }
   else
   {
      userId = token.userId.value();
   }

   std::string formattedCreatedAt = date_time::format(token.createdAt, date_time::kIso8601Format);
   std::string formattedExpiresAt = date_time::format(token.expiresAt, date_time::kIso8601Format);

   Transaction transaction(connection);

   Query query = connection->query(
       "INSERT INTO session_refresh_tokens "
       "(refresh_token_key, user_id, session_id, job_uuid, created_at, expires_at, token_status) "
       "VALUES (:key, :user_id, :session_id, :job_uuid, :created_at, :expires_at, :status)")
       .withInput(token.refreshTokenKey, "key")
       .withInput(userId, "user_id")
       .withInput(token.sessionId, "session_id")
       .withInput(token.jobUuid, "job_uuid")
       .withInput(formattedCreatedAt, "created_at")
       .withInput(formattedExpiresAt, "expires_at")
       .withInput(token.tokenStatus, "status");

   Error error = connection->execute(query);
   if (error)
      return Unexpected(error);

   std::string rpcFormattedExpiresAt = date_time::format(rpcCookie.expires(), date_time::kIso8601Format);
   auto cookieHash = AuthTokenStore::hashToken(rpcCookie.value());
   if (!cookieHash)
      return Unexpected(cookieHash.error());

   Query rpcCookieQuery = connection->query(
      "INSERT INTO rpc_cookies "
      "(rpc_cookie_hash, refresh_token_key, user_id, expires_at, status) "
      "VALUES (:rpc_cookie_hash, :token_key, :user_id, :expires_at, 'active')")
      .withInput(cookieHash.value(), "rpc_cookie_hash")
      .withInput(token.refreshTokenKey, "token_key")
      .withInput(userId, "user_id")
      .withInput(rpcFormattedExpiresAt, "expires_at");

   Error rpcCookieError = connection->execute(rpcCookieQuery);
   if (rpcCookieError)
      return Unexpected(rpcCookieError);

   transaction.commit();

   RefreshToken cachedToken = token;
   cachedToken.userId = userId;
   cachedToken.plainTextToken.clear(); // Don't cache plain text token value

   rpcCookieCache_.insert(cookieHash.value(), kNotUsed);

   return cachedToken;
}

Error RefreshTokenStore::deleteToken(const std::string& hashedKey)
{
   const auto connection = getConnection_();
   if (!connection)
      return systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION);

   Transaction transaction(connection);
   
   // Get all RPC cookies that will be cascade deleted first
   Query selectCookiesQuery = connection->query(
       "SELECT rpc_cookie_hash FROM rpc_cookies WHERE refresh_token_key = :key")
       .withInput(hashedKey);
   
   Rowset cookieRows;
   Error error = connection->execute(selectCookiesQuery, cookieRows);
   if (error)
      return error;
   
   // Delete token will cascade delete related RPC cookies
   Query deleteQuery = connection->query(
       "DELETE FROM session_refresh_tokens WHERE refresh_token_key = :key")
       .withInput(hashedKey);

   error = connection->execute(deleteQuery);
   if (error)
      return error;
   
   transaction.commit();

   for (const auto& row : cookieRows)
   {
      std::string cookieHash = row.get<std::string>(0);
      if (!cookieHash.empty())
         rpcCookieCache_.remove(cookieHash);
   }

   return Success();
}

Result<RefreshToken> RefreshTokenStore::getTokenForSessionId(
      const std::string& sessionId)
{
   const auto connection = getConnection_();
   if (!connection)
      return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION));

   std::string refreshTokenKey, jobUuid, tokenStatus, createdAtStr, expiresAtStr;
   int userId;
   boost::optional<std::string> revokedAtStr, revocationReason;

   Query query = connection->query(
       "SELECT refresh_token_key, user_id, job_uuid, created_at, expires_at, "
       "token_status, revoked_at, revocation_reason "
       "FROM session_refresh_tokens "
       "WHERE session_id = :session_id AND token_status = 'active'")
       .withInput(sessionId, "session_id")
       .withOutput(refreshTokenKey)
       .withOutput(userId)
       .withOutput(jobUuid)
       .withOutput(createdAtStr)
       .withOutput(expiresAtStr)
       .withOutput(tokenStatus)
       .withOutput(revokedAtStr)
       .withOutput(revocationReason);

   Error error = connection->execute(query);
   if (error)
      return Unexpected(error);

   if (refreshTokenKey.empty())
      return Unexpected(systemError(boost::system::errc::no_such_file_or_directory,
                        "No active token found for sessionId: " + sessionId,
                        ERROR_LOCATION));

   ptime createdAt, expiresAt;
   if (!date_time::parseUtcTimeFromIso8601String(createdAtStr, &createdAt))
      return Unexpected(systemError(boost::system::errc::invalid_argument,
                        "Failed to parse created_at timestamp",
                        ERROR_LOCATION));

   if (!date_time::parseUtcTimeFromIso8601String(expiresAtStr, &expiresAt))
      return Unexpected(systemError(boost::system::errc::invalid_argument,
                        "Failed to parse expires_at timestamp",
                        ERROR_LOCATION));

   const auto now = second_clock::universal_time();
   if (expiresAt < now)
      return Unexpected(systemError(boost::system::errc::permission_denied,
                        "Token has expired",
                        ERROR_LOCATION));

   RefreshToken token;
   token.refreshTokenKey = refreshTokenKey;
   token.userId = userId;
   token.sessionId = sessionId;
   token.jobUuid = jobUuid;
   token.createdAt = createdAt;
   token.expiresAt = expiresAt;
   token.tokenStatus = tokenStatus;

   if (revokedAtStr.has_value())
   {
      ptime revokedAt;
      if (date_time::parseUtcTimeFromIso8601String(revokedAtStr.get(), &revokedAt))
         token.revokedAt = revokedAt;
   }

   if (revocationReason.has_value())
      token.revocationReason = revocationReason;

   return token;
}

core::Result<RefreshToken> RefreshTokenStore::getTokenForKey(const std::string& key)
{
   const auto connection = getConnection_();
   if (!connection)
      return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION));

   std::string refreshTokenKey, jobUuid, tokenStatus, createdAtStr, expiresAtStr;
   int userId;
   boost::optional<std::string> sessionId, revokedAtStr, revocationReason;
   std::string identifier = AuthTokenStore::getTokenIdentity(key);

   Query query = connection->query(
       "SELECT refresh_token_key, user_id, session_id, job_uuid, created_at, expires_at, "
       "token_status, revoked_at, revocation_reason "
       "FROM session_refresh_tokens "
       "WHERE refresh_token_key = :key")
       .withInput(key, "key")
       .withOutput(refreshTokenKey)
       .withOutput(userId)
       .withOutput(sessionId)
       .withOutput(jobUuid)
       .withOutput(createdAtStr)
       .withOutput(expiresAtStr)
       .withOutput(tokenStatus)
       .withOutput(revokedAtStr)
       .withOutput(revocationReason);

   Error error = connection->execute(query);
   if (error)
      return Unexpected(error);

   if (refreshTokenKey.empty())
      return Unexpected(systemError(boost::system::errc::no_such_file_or_directory,
                        "No token found for key ID" + identifier,
                        ERROR_LOCATION));

   ptime createdAt, expiresAt;
   if (!date_time::parseUtcTimeFromIso8601String(createdAtStr, &createdAt))
      return Unexpected(systemError(boost::system::errc::invalid_argument,
                        "Failed to parse created_at timestamp",
                        ERROR_LOCATION));

   if (!date_time::parseUtcTimeFromIso8601String(expiresAtStr, &expiresAt))
      return Unexpected(systemError(boost::system::errc::invalid_argument,
                        "Failed to parse expires_at timestamp",
                        ERROR_LOCATION));
   

   RefreshToken token;
   token.refreshTokenKey = refreshTokenKey;
   token.userId = userId;
   token.sessionId = sessionId;
   token.jobUuid = jobUuid;
   token.createdAt = createdAt;
   token.expiresAt = expiresAt;
   token.tokenStatus = tokenStatus;

   if (revokedAtStr.has_value())
   {
      ptime revokedAt;
      if (date_time::parseUtcTimeFromIso8601String(revokedAtStr.get(), &revokedAt))
         token.revokedAt = revokedAt;
   }

   if (revocationReason.has_value())
      token.revocationReason = revocationReason;

   return token;
}

Error RefreshTokenStore::deleteTokensForJobUuid(
   const std::string& jobUuid)
{
   const auto connection = getConnection_();
   if (!connection)
      return systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION);

   Transaction transaction(connection);
   
   // Deleting tokens cascade deletes associated RPC cookies
   // So we make sure to gather affected cookies to update our cache
   Query selectQuery = connection->query(
       "SELECT rc.rpc_cookie_hash "
       "FROM session_refresh_tokens srt "
       "LEFT JOIN rpc_cookies rc ON srt.refresh_token_key = rc.refresh_token_key "
       "WHERE srt.job_uuid = :job_uuid")
       .withInput(jobUuid, "job_uuid");
   
   Rowset rows;
   Error error = connection->execute(selectQuery, rows);
   if (error)
      return error;

   // Delete token(s) (cascade deletes RPC cookies)
   Query deleteQuery = connection->query(
       "DELETE FROM session_refresh_tokens "
       "WHERE job_uuid = :job_uuid")
       .withInput(jobUuid);

   error = connection->execute(deleteQuery);
   if (error)
      return error;
   
   transaction.commit();
   
   // Now update cache to remove any deleted cookies
   for (const auto& row : rows)
   {
      std::string cookieHash = row.get<std::string>(0);
      
      if (!cookieHash.empty())
         rpcCookieCache_.remove(cookieHash);
   }

   return Success();
}

Error RefreshTokenStore::deleteUserTokens(const std::string& username)
{
   int userId;
   Error error = storage::getLicensedUserKeyForUsername(username, userId);
   if (error)
   {
      error.addProperty("description", "No user in database found for revokeUserTokens");
      error.addProperty("username", username);
      return error;
   }

   const auto connection = getConnection_();

   // rpc_cookie table rows are removed with cascade delete
   Query deleteTokensQuery = connection->query(
       "DELETE FROM session_refresh_tokens "
       "WHERE user_id = :user_id")
       .withInput(userId);

   error = connection->execute(deleteTokensQuery);
   if (error)
      return error;

   int numTokensRemoved = deleteTokensQuery.getAffectedRows();

   LOG_DEBUG_MESSAGE("Revoked " + std::to_string(numTokensRemoved) + " tokens for user: " + username +
                     " clearing cookie cache - removing: " + std::to_string(rpcCookieCache_.size()) + " cookies");

   rpcCookieCache_.clear();

   return Success();
}

void RefreshTokenStore::clearCookieCache()
{
   LOG_DEBUG_MESSAGE("Clearing RPC cookie cache - removing: " + std::to_string(rpcCookieCache_.size()) + " cookies");
   rpcCookieCache_.clear();
}

Error RefreshTokenStore::revokeToken(const std::string& hashedKey)
{
   const auto connection = getConnection_();
   if (!connection)
      return systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION);

   const auto now = second_clock::universal_time();
   std::string formattedRevokedAt = date_time::format(now, date_time::kIso8601Format);

   Query query = connection->query(
       "UPDATE session_refresh_tokens "
       "SET token_status = :status, revoked_at = :revoked_at, revocation_reason = 'rotation' "
       "WHERE refresh_token_key = :key")
       .withInput(kRefreshTokenRevoked, "status")
       .withInput(formattedRevokedAt, "revoked_at")
       .withInput(hashedKey, "key");

   Error error = connection->execute(query);
   if (error)
      return error;

   return Success();
}

Result<RefreshToken> RefreshTokenStore::findTokenInDatabase(const std::string& hashedKey)
{
   const auto connection = getConnection_();
   if (!connection)
      return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION));

   std::string jobUuid, tokenStatus, createdAtStr, expiresAtStr;
   int userId;
   boost::optional<std::string> sessionId, revokedAtStr, revocationReason;

   Query query = connection->query(
       "SELECT user_id, session_id, job_uuid, created_at, expires_at, "
       "token_status, revoked_at, revocation_reason "
       "FROM session_refresh_tokens WHERE refresh_token_key = :key")
       .withInput(hashedKey)
       .withOutput(userId)
       .withOutput(sessionId)
       .withOutput(jobUuid)
       .withOutput(createdAtStr)
       .withOutput(expiresAtStr)
       .withOutput(tokenStatus)
       .withOutput(revokedAtStr)
       .withOutput(revocationReason);

   Error error = connection->execute(query);
   if (error)
      return Unexpected(error);

   ptime createdAt, expiresAt;
   if (!date_time::parseUtcTimeFromIso8601String(createdAtStr, &createdAt))
      return Unexpected(systemError(boost::system::errc::invalid_argument,
                        "Failed to parse created_at timestamp",
                        ERROR_LOCATION));

   if (!date_time::parseUtcTimeFromIso8601String(expiresAtStr, &expiresAt))
      return Unexpected(systemError(boost::system::errc::invalid_argument,
                        "Failed to parse expires_at timestamp",
                        ERROR_LOCATION));

   RefreshToken token;
   token.refreshTokenKey = hashedKey;
   token.userId = userId;
   token.sessionId = sessionId;
   token.jobUuid = jobUuid;
   token.createdAt = createdAt;
   token.expiresAt = expiresAt;
   token.tokenStatus = tokenStatus;

   if (revokedAtStr.has_value() && !revokedAtStr.get().empty())
   {
      ptime revokedAt;
      if (date_time::parseUtcTimeFromIso8601String(revokedAtStr.get(), &revokedAt))
         token.revokedAt = revokedAt;
   }

   if (revocationReason.has_value())
      token.revocationReason = revocationReason;

   return token;
}

core::Result<RpcCookie> RefreshTokenStore::getCookieForHashFromDatabase(
      const std::string& cookieHash)
{
   const auto connection = getConnection_();
   if (!connection)
      return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION));
   RpcCookie rpcCookie;
   std::string expiresAtStr;
   boost::optional<std::string> revokedAtStr;
   Query query = connection->query(
         "SELECT rpc_cookie_hash, refresh_token_key, user_id, expires_at, status, revoked_at, revocation_reason "
         "FROM rpc_cookies WHERE rpc_cookie_hash = :cookie_hash")
         .withInput(cookieHash, "cookie_hash")
         .withOutput(rpcCookie.rpcCookieHash)
         .withOutput(rpcCookie.refreshTokenKey)
         .withOutput(rpcCookie.userId)
         .withOutput(expiresAtStr)
         .withOutput(rpcCookie.status)
         .withOutput(revokedAtStr)
         .withOutput(rpcCookie.revocationReason);

   Error error = connection->execute(query);
   if (error)
      return Unexpected(error);

   ptime expiresAt, revokedAt;
   if (!expiresAtStr.empty() && !date_time::parseUtcTimeFromIso8601String(expiresAtStr, &expiresAt))
      return Unexpected(systemError(boost::system::errc::invalid_argument,
                        "Failed to parse expires_at timestamp",
                        ERROR_LOCATION)); 
                        
   if (!revokedAtStr.has_value() || revokedAtStr.value().empty())
      rpcCookie.revokedAt = boost::none;
   else 
   {
      ptime revokedAt;
      if (date_time::parseUtcTimeFromIso8601String(revokedAtStr.value(), &revokedAt))
         rpcCookie.revokedAt = revokedAt;
   }
   rpcCookie.expiresAt = expiresAt;

   if (!rpcCookie.rpcCookieHash.empty())
   {
      rpcCookieCache_.insert(rpcCookie.rpcCookieHash, kNotUsed);
      return rpcCookie;
   }

   return Unexpected(systemError(boost::system::errc::no_such_file_or_directory,
                        "No RPC cookie found for hash: " + cookieHash,
                        ERROR_LOCATION));
}

core::Result<bool> RefreshTokenStore::isCookieHashInStore(const std::string& cookieHash)
{
   int notUsed;
   if (rpcCookieCache_.get(cookieHash, &notUsed))
   {
      stats_.cacheHits.fetch_add(1, std::memory_order_relaxed);
      return true;
   }
   
   boost::posix_time::ptime queryStart = boost::posix_time::microsec_clock::universal_time();
   
   auto cookieResult = getCookieForHashFromDatabase(cookieHash);
   
   boost::posix_time::time_duration queryTime = 
       boost::posix_time::microsec_clock::universal_time() - queryStart;
   stats_.cacheMisses.fetch_add(1, std::memory_order_relaxed);
   stats_.totalQueryTimeMs.fetch_add(queryTime.total_milliseconds(), std::memory_order_relaxed);
   
   if (cookieResult)
   {
      return true;
   }

   stats_.unknownLookup.fetch_add(1, std::memory_order_relaxed);
   LOG_INFO_MESSAGE("RPC cookie hash not found in store: " + cookieHash);
   
   return false;
}

core::Error RefreshTokenStore::cleanupInvalidTokensAndCookies() 
{
   const auto connection = getConnection_();
   if (!connection)
      return systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION);

   Transaction transaction(connection);

   std::string dateClause = connection->driver() == Driver::Sqlite ?
      "datetime(expires_at) <= datetime('now')" : 
      "TO_TIMESTAMP(expires_at, 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') <= CURRENT_TIMESTAMP";
   
   // Delete all tokens that are 
   //    1. expired, 
   //    2. not active, or
   //    3. don't have a valid session (if session_id is set)
   Query cleanupTokensQuery = connection->query(
      "DELETE FROM session_refresh_tokens "
      "WHERE token_status != 'active' "
      "OR " + dateClause + " "
      "OR (session_id IS NOT NULL "
           "AND NOT EXISTS ("
               "SELECT 1 FROM active_session_metadata asm "
               "WHERE session_refresh_tokens.session_id = COALESCE(asm.project, '') || asm.session_id"
           "))");

   Error error = connection->execute(cleanupTokensQuery);
   if (error)
      return error;

   // Delete all RPC cookies that are
   //    1. not active, or
   //    2. expired
   Query cleanupCookiesQuery = connection->query(
      "DELETE FROM rpc_cookies "
      "WHERE \"status\" != 'active' "
      "OR " + dateClause);

   error = connection->execute(cleanupCookiesQuery);
   if (error)
      return error;

   transaction.commit();

   return Success();
}

CookieCacheStats RefreshTokenStore::getCacheStatsSnapshot(bool reset)
{
   CookieCacheStats snapshot = stats_;
   snapshot.cacheSize = rpcCookieCache_.size();
   
   if (reset) {
      stats_.reset();
   }
   
   return snapshot;
}

} // namespace rpc_refresh
} // namespace session
} // namespace server
} // namespace rstudio
