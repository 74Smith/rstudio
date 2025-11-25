/*
 * RpcCookie.hpp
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

#ifndef SERVER_SESSION_RPC_COOKIE_HPP
#define SERVER_SESSION_RPC_COOKIE_HPP

#include <string>

#include <boost/optional.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

namespace rstudio::server::session::rpc_refresh {

/**
 * @brief RPC Cookie structure that maps to database rpc_cookies table
 */
struct RpcCookie
{
   std::string rpcCookieHash;          // Hashed cookie value (primary key in DB)
   std::string refreshTokenKey;        // FK to session_refresh_tokens.refresh_token_key
   int userId;                         // FK to licensed_users.user_id
   boost::posix_time::ptime expiresAt; // When cookie expires
   std::string status;                 // 'active', 'revoked', etc.
   boost::optional<boost::posix_time::ptime> revokedAt;  // When revoked (nullable)
   boost::optional<std::string> revocationReason;        // Why revoked (nullable)
};

} // namespace rstudio::server::session::rpc_refresh

#endif // SERVER_SESSION_RPC_COOKIE_HPP