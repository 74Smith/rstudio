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
#include <core/system/System.hpp>
#include <shared_core/SafeConvert.hpp>

#include <server/auth/api/AuthTokenStore.hpp>
#include <server_core/ServerDatabase.hpp>

#define kTokenStatusActive "active"
#define kTokenStatusRevoked "revoked"

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace boost::posix_time;

namespace rstudio::server::session {

SessionRefreshTokenManager::SessionRefreshTokenManager(
    DatabaseConnectionFactory getConnection,
    AuthTokenStoreFactory getTokenStore)
    : getConnection_(getConnection), 
      getTokenStore_(getTokenStore ? getTokenStore : []() -> auth::api::IAuthTokenStore& { return tokenStore(); })
{
}

Result<Token> SessionRefreshTokenManager::allocateToken(const std::string& username, const std::string& id, const boost::posix_time::ptime expiry)
{  
   Token t;

   auto plainTextToken = AuthTokenStore::generateToken();
   if (!plainTextToken)
      return Unexpected(plainTextToken.error());

   // Fill out token values that won't automatically be populated when inserting into database
   // such as created/last-used
   t.key = plainTextToken.value();
   t.identity = AuthTokenStore::getTokenIdentity(t.key);
   t.name = kRpcSessionRefreshTokenPrefix + t.identity;
   t.expiry = expiry;
   t.isHashed = false; // Token allocated here isn't hashed. It will be hashed before inserting into the database
   t.scope = {auth::api::Permission::READ, auth::api::AccessLevel::USER};
   t.apiTokenType = ApiTokenType::SESSION_REFRESH;
   t.username = username;

   return t;
}

core::Result<std::string> SessionRefreshTokenManager::recordTokenForSession(const Token& token, const std::string& sessionId)
{
   return recordTokenForID(token, sessionId, EntityType::SESSION);
}

core::Result<std::string> SessionRefreshTokenManager::recordTokenForJob(const Token& token, const std::string& uuid)
{
   return recordTokenForID(token, uuid, EntityType::JOB);
}

core::Result<std::string> SessionRefreshTokenManager::recordTokenForID(
                              const Token& token,
                              const std::string& id,
                              const EntityType& entity)
{
   const auto connection = getConnection_();
   if (!connection)
      return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION));

   auto result = getTokenStore_().addValidToken(token.name,
                                           token.scope,
                                           token.expiry,
                                           token.key,
                                           true,          // shouldHash
                                           false,         // isEphemeral
                                           std::string(), // filePath
                                           token.apiTokenType,
                                           token.username); // username

   if (!result)
      return result;

   // We use the hash as the key
   auto hashedTokenResult = auth::api::AuthTokenStore::hashToken(token.key);
   if (!hashedTokenResult)
      return hashedTokenResult;
   
   std::string tokenStatus = kTokenStatusActive;

   Error error = Success();
   if (entity == EntityType::SESSION)
   {
      Query query = connection
                     ->query("INSERT INTO session_refresh_tokens (session_id, "
                           "refresh_token_key, token_status) VALUES "
                           "(:session_id, :refresh_token_key, :token_status)")
                     .withInput(id, "session_id")
                     .withInput(hashedTokenResult.value(), "refresh_token_key")
                     .withInput(tokenStatus, "token_status");
                     
      error = connection->execute(query);
   }
   else if (entity == EntityType::JOB)
   {
      Query query = connection
                     ->query("INSERT INTO session_refresh_tokens (job_uuid, "
                             "refresh_token_key, token_status) VALUES "
                             "(:job_uuid, :refresh_token_key, :token_status)")
                     .withInput(id, "job_uuid")
                     .withInput(hashedTokenResult.value(), "refresh_token_key")
                     .withInput(tokenStatus, "token_status");

      error = connection->execute(query);
   }
   else
   {
      // Unlikely, but make some noise if ever the enum is expanded but
      // this if/else block isn't updated
      error = Error(boost::system::errc::invalid_argument,
                    "Invalid EntityType",
                     ERROR_LOCATION);
   }

   if (error)
      return Unexpected(error);
   
   return hashedTokenResult;
}

Result<std::string> SessionRefreshTokenManager::createTokenForSession(
   const std::string& username,
   const std::string& sessionId,
   ptime expiry)
{
   auto plainTextToken = allocateToken(username, sessionId, expiry);
   if (!plainTextToken)
      return Unexpected(plainTextToken.error());

   return recordTokenForSession(plainTextToken.value(), sessionId);
}

core::Result<auth::api::Token> SessionRefreshTokenManager::getActiveTokenForSession(const std::string& sessionId)
{
   const auto connection = getConnection_();
   if (!connection)
      return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION));

   // Join session_refresh_tokens with user_service_tokens to get all token info in one query
   std::string tokenKey;
   std::string tokenName;
   std::string created;
   std::string expires;
   std::string lastUsed;
   int permission;
   int accessLevel;
   int apiTokenTypeVal;
   std::string username;

   Query query = connection->query(
       "SELECT ust.key, ust.name, ust.created, ust.expires, ust.last_used, "
       "ust.permission, ust.access_level, ust.api_token_type, ust.username "
       "FROM session_refresh_tokens srt "
       "JOIN user_service_tokens ust ON srt.refresh_token_key = ust.key "
       "WHERE srt.session_id = :session_id AND srt.token_status = 'active'")
       .withInput(sessionId)
       .withOutput(tokenKey)
       .withOutput(tokenName)
       .withOutput(created)
       .withOutput(expires)
       .withOutput(lastUsed)
       .withOutput(permission)
       .withOutput(accessLevel)
       .withOutput(apiTokenTypeVal)
       .withOutput(username);

   Error error = connection->execute(query);
   if (error)
      return Unexpected(error);

   if (tokenKey.empty())
      return Unexpected(systemError(boost::system::errc::no_such_file_or_directory,
                        "No active refresh token found for session: " + sessionId,
                        ERROR_LOCATION));

   // Build the Token object from the database results
   auth::api::Scope scope;
   scope.permission = static_cast<auth::api::Permission>(permission);
   scope.accessLevel = static_cast<auth::api::AccessLevel>(accessLevel);

   ptime createdTime;
   ptime expiryTime;
   ptime lastUsedTime;

   // Parse the timestamps - expiry is required, others are best effort
   if (!date_time::parseUtcTimeFromIso8601String(expires, &expiryTime))
      return Unexpected(systemError(boost::system::errc::invalid_argument,
                        "Failed to parse expiry time for token: " + tokenName,
                        ERROR_LOCATION));
   
   if (!date_time::parseUtcTimeFromIso8601String(created, &createdTime))
      LOG_WARNING_MESSAGE("Failed to parse created time for token: " + tokenName);
   
   if (!date_time::parseUtcTimeFromIso8601String(lastUsed, &lastUsedTime))
      LOG_WARNING_MESSAGE("Failed to parse last used time for token: " + tokenName);

   auth::api::Token token;
   token.key = tokenKey;
   token.name = tokenName;
   token.created = createdTime;
   token.expiry = expiryTime;
   token.lastUsed = lastUsedTime;
   token.scope = scope;
   token.apiTokenType = static_cast<auth::api::ApiTokenType>(apiTokenTypeVal);
   token.username = username;
   token.isHashed = true;  // SESSION_REFRESH tokens are always hashed
   token.isEphemeral = false;  // SESSION_REFRESH tokens are not ephemeral

   return token;
}

core::Result<bool> SessionRefreshTokenManager::isTokenRevoked(const std::string& refreshTokenKey)
{
   const auto connection = getConnection_();
   if (!connection)
      return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION));

   std::string isActive;
   Query query = connection
                     ->query("SELECT token_status FROM session_refresh_tokens "
                             "WHERE refresh_token_key = :key")
                     .withInput(refreshTokenKey)
                     .withOutput(isActive);

   Error error = connection->execute(query);
   if (error)
      return Unexpected(error);

   if (isActive.empty())
   {
      return false;
   }

   return (isActive == kTokenStatusRevoked);
}

core::Result<bool> SessionRefreshTokenManager::deleteTokenForSessionId(const std::string& sessionId, const std::string& username)
{
   const auto connection = getConnection_();
   if (!connection)
      return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
                        "Failed to get database connection",
                        ERROR_LOCATION));

   // First, get the token name for the session so we can revoke it from the token store
   std::string tokenName;
   Query selectQuery = connection->query(
       "SELECT ust.name "
       "FROM session_refresh_tokens srt "
       "JOIN user_service_tokens ust ON srt.refresh_token_key = ust.key "
       "WHERE srt.session_id = :session_id AND srt.token_status = 'active'")
       .withInput(sessionId, "session_id")
       .withOutput(tokenName);

   Error error = connection->execute(selectQuery);
   if (error)
      return Unexpected(error);

   // If no token found, consider it already deleted (success)
   if (tokenName.empty())
      return true;

   // Delete from session_refresh_tokens table
   Query deleteQuery = connection->query(
       "DELETE FROM session_refresh_tokens "
       "WHERE session_id = :session_id AND token_status = 'active'")
       .withInput(sessionId, "session_id");

   error = connection->execute(deleteQuery);
   if (error)
      return Unexpected(error);

   // Also remove the token from the AuthTokenStore (user_service_tokens table)
   bool revokeResult = getTokenStore_().revokeToken(tokenName);
   if (!revokeResult)
   {
      LOG_WARNING_MESSAGE("Failed to revoke token from AuthTokenStore for session: " + sessionId);
      // Don't return an error since we successfully deleted from session_refresh_tokens
      // The token might have already been revoked or might not exist in the token store
   }

   return true;
}

SessionRefreshTokenManager& sessionRefreshTokenManager()
{
   static const auto getConnection = []()
   { return server_core::database::getConnection(); };
   static SessionRefreshTokenManager manager(getConnection);
   return manager;
}

} // namespace rstudio::server::session
