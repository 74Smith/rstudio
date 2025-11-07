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
#include <shared_core/Error.hpp>

namespace rstudio::server::auth::api {
   class IAuthTokenStore;
   struct Token;
}

namespace rstudio::server::session {

const std::string kRpcSessionRefreshTokenPrefix = "rpc-refresh-";
const boost::posix_time::time_duration kDefaultSessionRefreshDuration(24, 0, 0, 0);

// The entity type (session or job) that a token is tied to
enum class EntityType 
{
   SESSION = 0,
   JOB
};

using AuthTokenStoreFactory = std::function<auth::api::IAuthTokenStore&()>;

/**
 * @brief Manages the lifecycle of session refresh tokens
 *
 * This class coordinates session-to-refresh-token relationships by managing
 * the session_refresh_tokens and refresh_token_rpc_cookies tables. 
 *
 * Responsibilities:
 * - Creating refresh tokens for sessions
 * - Tracking active/inactive status for reuse detection
 * - Managing RPC cookies issued from refresh tokens
 * - Revoking tokens and cookies on session end
 */
class SessionRefreshTokenManager
{
public:
   /**
    * @brief Constructs a SessionRefreshTokenManager
    *
    * @param getConnection Factory function for database connections
    * @param getTokenStore Factory function for auth token store (defaults to singleton)
    */
   SessionRefreshTokenManager(core::database::DatabaseConnectionFactory getConnection,
                              AuthTokenStoreFactory getTokenStore = nullptr);
   
   /**
    * @brief Calculates the token expiry from now.
    * 
    * @param hoursFromNow Number of hours, relative from now, that the token should expire
    * 
    * @return Absolute  boost::ptime when the default token expiry will lapse
    */
   inline static boost::posix_time::ptime tokenExpiryFromNow(const int hoursFromNow = 24) 
   {
      return boost::posix_time::second_clock::universal_time() + 
             boost::posix_time::time_duration(hoursFromNow, 0, 0, 0); 
   }

   /**
    * @brief Allocate, but do not store in DB, a refresh token
    * 
    * @return core::Result<std::string> Plain text token string on success, Error otherwise
    */
   core::Result<auth::api::Token> allocateToken(const std::string& username, const std::string& id, const boost::posix_time::ptime expiry = tokenExpiryFromNow());

   /**
    * @brief Records the provided token as the refresh token for the provided Session's ID
    * 
    * @param token The plain text token to record
    * @param sessionId The session ID to associate with the provided token
    * 
    * @return Token hash on success, Error otherwise
    */
   core::Result<std::string> recordTokenForSession(const auth::api::Token& token, const std::string& sessionId);
   
   /**
    * @brief Records the provided token as the refresh token for the provided Job's UUID
    * 
    * @param token The plain text token to record
    * @param uuid The UUID (note, NOT the Job Launcher Job ID) to associate with the provided token
    * 
    * @return Token hash on success, Error otherwise
    */
   core::Result<std::string> recordTokenForJob(const auth::api::Token& token, const std::string& uuid);

   core::Result<std::string> recordTokenForID(const auth::api::Token& token,
                                const std::string& id,
                                const EntityType& entity);

   /**
    * @brief Creates a refresh token for a session
    *
    * @param username The username that owns the session
    * @param sessionId The session ID from active_session_metadata
    * @param expiry The expiry time for the refresh token (typically 7-30 days)
    * @return core::Result<std::string> Plain text token string if successful, Error otherwise
    */
   core::Result<std::string> createTokenForSession(const std::string& username,
                                const std::string& sessionId,
                                boost::posix_time::ptime expiry);

   /**
    * @brief Finds the active refresh token for a session
    *
    * @param sessionId The session ID to look up
    * @return core::Result<auth::api::Token> Token if found, Error otherwise
    */
   core::Result<auth::api::Token> getActiveTokenForSession(const std::string& sessionId);

   /**
    * @brief Checks if a refresh token has been revoked
    *
    * @param refreshTokenKey The hashed refresh token key to check
    * @return core::Result<bool> True if token was found and revoked, False if active, Error otherwise
    */
   core::Result<bool> isTokenRevoked(const std::string& refreshTokenKey);

   /**
    * @brief Delete the token from all tables in the database. This is a quick fix to tie us over until
    * "proper" token revocation gets implemented
    */
   core::Result<bool> deleteTokenForSessionId(const std::string& sessionId, const std::string& username);

private:
   core::database::DatabaseConnectionFactory getConnection_;
   AuthTokenStoreFactory getTokenStore_;
};

/**
 * @brief Get the singleton SessionRefreshTokenManager instance
 *
 * @return SessionRefreshTokenManager& Reference to the singleton instance
 */
SessionRefreshTokenManager& sessionRefreshTokenManager();

} // namespace rstudio::server::session

#endif // SERVER_SESSION_REFRESH_TOKEN_MANAGER_HPP
