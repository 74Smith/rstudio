/*
 * RefreshTokenStore.hpp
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

#ifndef SERVER_SESSION_REFRESH_TOKEN_STORE_HPP
#define SERVER_SESSION_REFRESH_TOKEN_STORE_HPP

#include <string>
#include <unordered_map>
#include <functional>
#include <atomic>

#include <boost/optional.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

#include <core/Database.hpp>
#include <core/Result.hpp>
#include <core/collection/LruCache.hpp>
#include <core/http/Cookie.hpp>
#include <shared_core/Error.hpp>

#include <server/session/RefreshToken.hpp>
#include <server/session/RpcCookie.hpp>

namespace rstudio {
namespace server {
namespace session {
namespace rpc_refresh {

/**
 * @brief Stats structure for cookie cache performance monitoring
 */
struct CookieCacheStats {
   CookieCacheStats() = default;

   CookieCacheStats(const CookieCacheStats& other) 
      : cacheHits(other.cacheHits.load()),
        cacheMisses(other.cacheMisses.load()),
        totalQueryTimeMs(other.totalQueryTimeMs.load()),
        unknownLookup(other.unknownLookup.load()),
        cacheSize(other.cacheSize),
        statsStartTime(other.statsStartTime)
   {}
   
   CookieCacheStats& operator=(const CookieCacheStats& other) {
      if (this != &other) {
         cacheHits.store(other.cacheHits.load());
         cacheMisses.store(other.cacheMisses.load());
         totalQueryTimeMs.store(other.totalQueryTimeMs.load());
         unknownLookup.store(other.unknownLookup.load());
         cacheSize = other.cacheSize;
         statsStartTime = other.statsStartTime;
      }
      return *this;
   }

   void reset() {
      cacheHits.store(0);
      cacheMisses.store(0);
      totalQueryTimeMs.store(0);
      unknownLookup.store(0);
      cacheSize = 0;
      statsStartTime = boost::posix_time::microsec_clock::universal_time();
   }

   std::atomic<long> cacheHits{0};
   std::atomic<long> cacheMisses{0};
   std::atomic<long> totalQueryTimeMs{0};
   std::atomic<long> unknownLookup{0}; // RPC Cookie that's not in cache or DB
   long cacheSize = 0;
   
   boost::posix_time::ptime statsStartTime;
};

/**
 * @brief Database storage layer for session refresh tokens
 */
class RefreshTokenStore
{
public:
   RefreshTokenStore(core::database::DatabaseConnectionFactory getConnection);

   /**
    * @brief Allocates a refresh token (in-memory only, not stored in DB)
    *
    * @param username Username of the user that owns the token
    * @param jobUuid UUID of the associated job
    * @param sessionId Optional session ID of the associated session
    * @param expiresAt Absolute time point when token expires
    * @return Result containing a fully-populated RefreshToken on success, error otherwise
    */
   core::Result<RefreshToken> allocateToken(
      const std::string& username,
      const std::string& jobUuid, 
      const boost::optional<std::string>& sessionId,
      const boost::posix_time::ptime& expiresAt);

   /**
    * @brief Associates a token with an ID and stores in database
    *
    * @param token The RefreshToken to store (must have plainTextToken populated)
    * @return Result containing RefreshToken on success, error otherwise
    */
   core::Result<RefreshToken> associateWithId(
      const RefreshToken& token, const core::http::Cookie& rpcCookie);

   /**
    * @brief Deletes a token by hashed key
    *
    * @param hashedKey The hashed token key to delete
    * @return Success() on success, error otherwise
    */
   core::Error deleteToken(const std::string& hashedKey);

   /**
    * @brief Gets the active token for a session ID
    *
    * @param sessionId Session ID of the associated session
    * @return Result containing RefreshToken on success, error otherwise
    */
   core::Result<RefreshToken> getTokenForSessionId(
      const std::string& sessionId);

   /**
    * @brief Gets the active token for a job's UUID
    *
    * @param jobUuid UUID of the associated job
    * @return Result containing RefreshToken on success, error otherwise
    */
   core::Result<RefreshToken> getTokenForJobUuid(
      const std::string& jobUuid);

   /**
    * @brief Gets a token by its key
    *
    * @param key The token key to look for
    * @return Result containing RefreshToken on success, error otherwise
    */
   core::Result<RefreshToken> getTokenForKey(
      const std::string& key);

   /**
    * @brief Deletes all tokens for a job UUID
    *
    * @param jobUuid UUID of the job whose tokens should be deleted
    * @return Result containing success on success, error otherwise
    */
   core::Error deleteTokensForJobUuid(
      const std::string& jobUuid);

   /**
    * @brief Revokes a token 
    *
    * @param hashedKey The hashed token key to revoke
    * @return Result containing success on success, error otherwise
    */
   core::Error revokeToken(const std::string& hashedKey);

   /**
    * @brief Removes all tokens and cookies for a given user
    *
    * @param username The username of the user whose tokens will be removed.
    * @return Returns an error if the user does not exist or there is a database failure.
    */
   core::Error deleteUserTokens(const std::string& username);

   /**
    * @brief Gets an RPC cookie by its hash from the database
    * 
    * @param cookieHash The hashed cookie value to look for
    * @return Result containing RpcCookie on success, error otherwise
    */
   core::Result<RpcCookie> getCookieForHashFromDatabase(
      const std::string& cookieHash);

   /**
    * @brief Checks if a given cookie hash exists in the either the cache or database
    * 
    * @param cookieHash The cookie hash to look for
    * @return Result containing boolean (true if found, false if not) on success, error otherwise
    */
   core::Result<bool> isCookieHashInStore(
      const std::string& cookieHash);

   /**
    * @brief Cleans up invalid/expired tokens and associated cookies from the database
    * @return Error indicating success or failure
    */
   core::Error cleanupInvalidTokensAndCookies();

   /**
    * @brief Clears any memory caches, like when a user is locked and tokens removed on another node.
    */
   void clearCookieCache();

   /**
    * @brief Get a snapshot of current cache stats
    *
    * @param reset Whether to reset stats after taking snapshot
    * @return Current cache statistics
    */
   CookieCacheStats getCacheStatsSnapshot(bool reset = false);

private:

   /**
    * @brief Queries database for a token by hashed key
    *
    * @param hashedKey The hashed key to look for
    * @return Result containing RefreshToken on success, error otherwise
    */
   core::Result<RefreshToken> findTokenInDatabase(const std::string& hashedKey);

   core::database::DatabaseConnectionFactory getConnection_;
   core::collection::MultiIndexLruCache<std::string, std::string> rpcCookieCache_;
   CookieCacheStats stats_;
};

} // namespace rpc_refresh
} // namespace session
} // namespace server
} // namespace rstudio

#endif // SERVER_SESSION_REFRESH_TOKEN_STORE_HPP
