/*
 * SessionRefreshTokenManager.hpp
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

#ifndef SERVER_SESSION_REFRESH_TOKEN_MANAGER_HPP
#define SERVER_SESSION_REFRESH_TOKEN_MANAGER_HPP

#include <string>
#include <functional>

#include <boost/date_time/posix_time/posix_time.hpp>

#include <core/Database.hpp>
#include <core/Result.hpp>
#include <core/http/Cookie.hpp>
#include <shared_core/Error.hpp>

#include <server/session/RefreshToken.hpp>
#include <server/session/RefreshTokenStore.hpp>

namespace rstudio::server::session::rpc_refresh {

// defaul RPC cookie duration: 1 hour
const boost::posix_time::time_duration kDefaultRpcCookieDuration = boost::posix_time::time_duration(365, 0, 0, 0);

/**
 * @brief Manages the lifecycle of session refresh tokens
 */
class SessionRefreshTokenManager
{
public:
   /**
    * @brief Constructs a SessionRefreshTokenManager
    *
    * @param getConnection Factory function for database connections
    */
   SessionRefreshTokenManager(core::database::DatabaseConnectionFactory getConnection);

   /**
    * @brief Initializes the refresh token management class
    *
    * @return Success on success, error otherwise
    */
   core::Error initialize();
   
   /**
    * @brief Calculates the token expiry from now.
    * 
    * @param hoursFromNow Number of hours, relative from now, that the token should expire
    * 
    * @return Absolute boost::ptime when the default token expiry will lapse
    */
   inline static boost::posix_time::ptime tokenExpiryFromNow(const int hoursFromNow = 24) 
   {
      return boost::posix_time::second_clock::universal_time() + 
             boost::posix_time::time_duration(hoursFromNow, 0, 0, 0); 
   }

   /**
    * @brief Allocate, but do not store in DB, a refresh token
    * 
    * @param username Username of the user that owns the token
    * @param jobUuid UUID of the associated job
    * @param sessionId Optional session ID of the associated session
    * @param expiry Absolute time point when token expires
    * @return Result containing RefreshToken on success, error otherwise
    */
   core::Result<RefreshToken> allocateToken(const std::string& username, 
      const std::string& jobUuid, 
      const boost::optional<std::string>& sessionId,
      const boost::posix_time::ptime& expiry = tokenExpiryFromNow());

   /**
    * @brief Creates an RPC secure cookie for the given user
    * @param username The username for whom to create the cookie
    * @param validDuration The duration for which the cookie should be valid
    * @return Result containing the created http::Cookie on success, error otherwise
    */
   core::http::Cookie createRpcCookie(const std::string& username, 
                                      const std::string& uuid,
                                      const boost::posix_time::time_duration& validDuration = kDefaultRpcCookieDuration);

   /**
    * @brief Records a token and RPC Cookie in the database with an assigned ID
    *
    * @param token The RefreshToken to record in the database
    * @param rpcCookie The RPC cookie to record in the database
    * @return Result containing the recorded RefreshToken on success, error otherwise
    */
   core::Result<RefreshToken> recordTokenForID(const RefreshToken& token, 
                                               const core::http::Cookie& rpcCookie);

   /**
    * @brief Creates a refresh token for a session
    *
    * @param username The username that owns the session
    * @param jobUuid UUID of the associated job
    * @param sessionId Optional session ID of the associated session
    * @param expiry The expiry time for the refresh token (typically 7-30 days)
    * @return Result containing RefreshToken on success, error otherwise
    */
   core::Result<RefreshToken> createTokenForSession(const std::string& username,
                                const std::string& jobUuid, 
                                const boost::optional<std::string>& sessionId,
                                boost::posix_time::ptime expiry = tokenExpiryFromNow());

   /**
    * @brief Finds the active refresh token for a session
    *
    * @param sessionId The session ID to look up
    * @return Result containing RefreshToken on success, error otherwise
    */
   core::Result<RefreshToken> getActiveTokenForSession(const std::string& sessionId);

   /**
    * @brief Checks if a refresh token has been revoked
    *
    * @param refreshTokenKey The hashed refresh token key to check
    * @return Result containing boolean (true if revoked, false if active) on success, error otherwise
    */
   core::Result<bool> isTokenRevoked(const std::string& refreshTokenKey);

   /**
    * @brief Delete the tokens for a given job UUID.
    *
    * @param jobUuid UUID of the job whose tokens should be deleted
    * @return Result containing boolean (true if deleted, false if not found) on success, error otherwise
    */
   core::Result<bool> deleteTokensForJobUuid(const std::string& jobUuid);

   /**
    * @brief Removes all tokens and cookies for a given user
    *
    * @param username The username of the user whose tokens will be removed.
    * @return Returns a Result containing true if the operation is successful, otherwise an error.
    */
   core::Result<bool> deleteUserTokens(const std::string& username);

   /**
    * @brief Rotates a refresh token by creating a new one and invalidating the old
    *
    * @param tokenString The current token string to rotate
    * @return Result containing new RefreshToken on success, error otherwise
    */
   core::Result<RefreshToken> rotateToken(const std::string& tokenString);

   /**
    * @brief Checks if a given cookie string exists in the RefreshTokenStore
    *
    * @param cookieString The cookie string to look for
    * @return Result containing boolean (true if found, false if not) on success, error otherwise
    */
   core::Result<bool> isCookieInStore(const std::string& cookieString);

   /**
    * @brief Clears any in-memory caches of tokens - to be called when users are removed from the system and
    * tokens cleared from the database on another node.
    */
   void clearCookieCache();


 private:
   RefreshTokenStore refreshTokenStore_;
   bool statsMonitorInitialized_;
   int statsMonitorMinutes_;
   
   /**
    * @brief Initialize stats monitoring
    */
   void initStatsMonitor();
   
   /**
    * @brief Log cache stats and return true to continue monitoring
    */
   bool logCacheStatsMonitor();
};

/**
 * @brief Get the singleton SessionRefreshTokenManager instance
 *
 * @return Reference to the singleton SessionRefreshTokenManager instance
 */
SessionRefreshTokenManager& sessionRefreshTokenManager();

/**
 * @brief Initialize the refresh token management system
 *
 * @return Success on success, error otherwise
 */
rstudio::core::Error initialize();

} // namespace rstudio::server::session::rpc_refresh


#endif // SERVER_SESSION_REFRESH_TOKEN_MANAGER_HPP
