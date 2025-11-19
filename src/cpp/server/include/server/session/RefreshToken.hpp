/*
 * RefreshToken.hpp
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

#ifndef SERVER_SESSION_REFRESH_TOKEN_HPP
#define SERVER_SESSION_REFRESH_TOKEN_HPP

#include <string>

#include <boost/date_time/posix_time/posix_time.hpp>

namespace rstudio {
namespace server {
namespace session {
namespace rpc_refresh{

enum class EntityType : int
{
   UNKNOWN = 0,
   SESSION = 1,
   JOB = 2
};

const std::string kRefreshTokenActive = "active";
const std::string kRefreshTokenRevoked = "revoked";

/**
 * @brief Refresh token structure that maps directly to session_refresh_tokens table
 */
struct RefreshToken
{
   std::string refreshTokenKey;              // Hashed token (primary key in DB)
   std::string identity;                     // Token identifier pre-pended to token
   std::string username;                     // Owner of the token
   boost::optional<int> userId;              // user_id FK to licensed_users. Not nullable, but optional to test if it's been set.
   boost::optional<std::string> sessionId;   // Session ID
   std::string jobUuid;                      // UUID of job
   boost::posix_time::ptime createdAt;       // When token was created
   boost::posix_time::ptime expiresAt;       // When token expires
   std::string tokenStatus;                  // 'active', 'revoked', etc.
   boost::optional<boost::posix_time::ptime> revokedAt;      // When revoked (nullable)
   boost::optional<std::string> revocationReason;            // Why revoked (nullable)

   // Transient field (not stored in DB, only used during allocation and session setup)
   std::string plainTextToken;          // Plain text token
};

} // namespace rpc_refresh
} // namespace session
} // namespace server
} // namespace rstudio

#endif // SERVER_SESSION_REFRESH_TOKEN_HPP
