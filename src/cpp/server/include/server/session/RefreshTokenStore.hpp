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

#include <boost/optional.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

#include <core/Result.hpp>
#include <core/Database.hpp>
#include <shared_core/Error.hpp>

#include <server/session/RefreshToken.hpp>

namespace rstudio {
namespace server {
namespace session {
namespace rpc_refresh {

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
      boost::posix_time::ptime expiresAt);

   /**
    * @brief Associates a token with an ID and stores in database
    *
    * @param token The RefreshToken to store (must have plainTextToken populated)
    * @return Result containing RefreshToken on success, error otherwise
    */
   core::Result<RefreshToken> associateWithId(
      const RefreshToken& token);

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

private:
   /**
    * @brief Loads all active tokens from database into cache
    *
    * @return Result containing success on success, error otherwise
    */
   core::Error loadTokensFromDatabase();

   /**
    * @brief Finds a token in cache by hashed key
    *
    * @param hashedKey The hashed key to look for
    * @return Optional containing RefreshToken if found in cache, empty otherwise
    */
   boost::optional<RefreshToken> findTokenByHashedKey(const std::string& hashedKey);

   /**
    * @brief Queries database for a token by hashed key
    *
    * @param hashedKey The hashed key to look for
    * @return Result containing RefreshToken on success, error otherwise
    */
   core::Result<RefreshToken> findTokenInDatabase(const std::string& hashedKey);

   core::database::DatabaseConnectionFactory getConnection_;
   std::unordered_map<std::string, RefreshToken> validTokens_;
};

/**
 * @brief Get the singleton RefreshTokenStore instance
 *
 * @return Reference to singleton RefreshTokenStore instance
 */
RefreshTokenStore& refreshTokenStore();

} // namespace rpc_refresh
} // namespace session
} // namespace server
} // namespace rstudio

#endif // SERVER_SESSION_REFRESH_TOKEN_STORE_HPP
