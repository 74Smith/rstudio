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

#include <core/Database.hpp>
#include <core/DateTime.hpp>
#include <core/system/Crypto.hpp>

#include <shared_core/system/Crypto.hpp>
#include <server_core/ServerDatabase.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/api/AuthTokenStore.hpp>

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace boost::posix_time;

namespace rstudio {
namespace server {
namespace session {
namespace rpc_refresh {

RefreshTokenStore::RefreshTokenStore(DatabaseConnectionFactory getConnection)
    : getConnection_(getConnection)
{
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
   auto cookieHash = AuthTokenStore::hashToken(rpcCookie.cookieHeaderValue());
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
   validTokens_[cachedToken.refreshTokenKey] = cachedToken;

   return cachedToken;
}

Error RefreshTokenStore::deleteToken(const std::string& hashedKey)
{
   const auto connection = getConnection_();
   if (!connection)
      return systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION);

   Query query = connection->query(
       "DELETE FROM session_refresh_tokens WHERE refresh_token_key = :key")
       .withInput(hashedKey);

   Error error = connection->execute(query);
   if (error)
      return error;

   validTokens_.erase(hashedKey);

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

   // First, get all token keys for this UUID so we can clean cache
   std::vector<std::string> tokenKeys;
   {
      Query selectQuery = connection->query(
          "SELECT refresh_token_key FROM session_refresh_tokens "
          "WHERE job_uuid = :job_uuid")
          .withInput(jobUuid, "job_uuid");

      Rowset rows;
      Error error = connection->execute(selectQuery, rows);
      if (error)
         return error;

      for (const Row& row : rows)
      {
         std::string key = row.get<std::string>(0);
         if (!key.empty())
            tokenKeys.push_back(key);
      }
   }

   Query deleteQuery = connection->query(
       "DELETE FROM session_refresh_tokens "
       "WHERE job_uuid = :job_uuid")
       .withInput(jobUuid);

   Error error = connection->execute(deleteQuery);
   if (error)
      return error;

   for (const auto& key : tokenKeys)
   {
      validTokens_.erase(key);
   }

   return Success();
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

   validTokens_.erase(hashedKey);

   return Success();
}

boost::optional<RefreshToken> RefreshTokenStore::findTokenByHashedKey(const std::string& hashedKey)
{
   auto it = validTokens_.find(hashedKey);
   if (it != validTokens_.end())
      return it->second;
   return boost::none;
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

RefreshTokenStore& refreshTokenStore()
{
   static const auto getConnection = []()
   {
      return server_core::database::getConnection();
   };

   static RefreshTokenStore instance(getConnection);
   return instance;
}

} // namespace rpc_refresh
} // namespace session
} // namespace server
} // namespace rstudio
