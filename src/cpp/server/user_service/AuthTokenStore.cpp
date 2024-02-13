/*
 * AuthTokenStore.cpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

#include "AuthTokenStore.hpp"

#include <boost/algorithm/string.hpp>

#include <core/Database.hpp>
#include <core/DateTime.hpp>
#include <core/system/Crypto.hpp>

#include <shared_core/system/Crypto.hpp>

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace boost::posix_time;

namespace rstudio {
namespace server {
namespace user_service {

Result<std::string> AuthTokenStore::generateToken()
{
   std::vector<unsigned char> token;
   Error error = system::crypto::random(24, token);
   if (error)
      return Unexpected(error);
   std::string randomToken = std::string(token.begin(), token.end());
   std::string base64Token;
   error = system::crypto::base64Encode(token.data(), token.size(), base64Token);
   if (error)
      return Unexpected(error);
   
   return base64Token;
}

Result<std::string> AuthTokenStore::hashToken(const std::string& plainTextToken)
{
   std::string hashedToken;

   Error error = system::crypto::sha256(plainTextToken, &hashedToken);
   if (error)
      return Unexpected(error);
   std::string base64Token;
   error = system::crypto::base64Encode(
       reinterpret_cast<const unsigned char*>(hashedToken.c_str()),
       hashedToken.size(),
       base64Token);
   if (error)
      return Unexpected(error);
   return getTokenIdentity(plainTextToken) + base64Token;
}

AuthTokenStore::AuthTokenStore(DatabaseConnectionFactory getConnection)
    : getConnection_(getConnection)
{
   Error error = loadTokensFromConnection();
   if (error)
      LOG_ERROR(error);
}

bool AuthTokenStore::validateRequest(const http::Request& request)
{
   // parse token from Authorization header
   const auto authHeader = request.headerValue("Authorization");
   if (authHeader.empty())
      return false;

   std::vector<std::string> bearerParts;
   boost::split(bearerParts, authHeader, boost::is_any_of(" "));

   if (bearerParts.size() != 2 || bearerParts[0] != "Bearer")
      return false;

   // set the scope
   Scope requestedScope={Permission::READ, AccessLevel::USER};
   if (request.method() == "POST" || request.method() == "PUT" ||
       request.method() == "DELETE" || request.method() == "PATCH")
      requestedScope.permission = Permission::WRITE;
   
   // check if request contains the shadowPassword attribute, if so the access level is ADMIN
   if (request.queryParamValue("attributes").find("shadowPassword") != std::string::npos)
      requestedScope.accessLevel = AccessLevel::ADMIN;

   // validate the token
   return validateToken(bearerParts[1], requestedScope);
}

Result<std::string> AuthTokenStore::addValidToken(const std::string& name,
                                                  Scope scope,
                                                  ptime expiry,
                                                  const std::string& plainTextToken,
                                                  bool shouldHash,
                                                  bool isEphemeral,
                                                  const std::string& filePath)
{
   const auto connection = getConnection_();
   if (!connection)
   {
      return Unexpected(
          systemError(boost::system::errc::resource_unavailable_try_again,
                      "Failed to get database connection",
                      ERROR_LOCATION));
   }

   Transaction transaction(connection);

   if (connection->driverName() == POSTGRESQL_DRIVER)
   {
      // Lock the table in the database to prevent concurrent writes
      // This will block until the lock is acquired
      Query query = connection->query(
          "LOCK TABLE user_service_tokens IN ACCESS EXCLUSIVE MODE");
      Error error = connection->execute(query);
      if (error)
         return Unexpected(error);
   }

   // If plainTextToken is empty, generate one
   std::string tokenKey = plainTextToken;
   if (tokenKey.empty())
   {
      auto generatedToken = generateToken();
      if (!generatedToken)
         return Unexpected(generatedToken.error());
      tokenKey = generatedToken.value();
   }

   // check if token already exists
   const auto existingToken = findToken(tokenKey);
   if (existingToken)
      return Unexpected(tokenExistsError(existingToken.get()));

   // check if the token exists by name
   const auto existingTokenByName = findTokenByName(name);
   if (existingTokenByName)
      return Unexpected(tokenExistsError(existingTokenByName.get()));

   // As a last resort, check the database if the token was added by another
   // server
   const auto existingTokenInDatabase =
       findTokenInDatabase(FindTokenBy::Name, name, connection);
   if (existingTokenInDatabase)
   {
      const auto token = existingTokenInDatabase.value();
      if (!token.key.empty())
      {
         // Add the token to the valid tokens map since we didn't find it
         // earlier
         validTokens_[token.key] = token;
         return Unexpected(tokenExistsError(token));
      }
   }
   else
      return Unexpected(existingTokenInDatabase.error());

   if (!shouldHash && !isEphemeral && scope.permission == Permission::WRITE)
      return Unexpected(systemError(
          boost::system::errc::invalid_argument,
          "Cannot add unhashed non-ephemeral tokens with write permissions",
          ERROR_LOCATION));

   std::string hashedToken = tokenKey;
   if (shouldHash)
   {
      const auto hashedTokenResult = hashToken(tokenKey);
      if (!hashedTokenResult)
         return Unexpected(hashedTokenResult.error());
      hashedToken = hashedTokenResult.value();
   }
   const auto now = second_clock::universal_time();

   if (!isEphemeral)
   {
      const auto formattedNow =
          date_time::format(now, date_time::kIso8601Format);
      const auto formattedExpiry =
          date_time::format(expiry, date_time::kIso8601Format);
      Query query =
          connection
              ->query("INSERT INTO user_service_tokens (key, name, created, "
                      "expires, last_used, permission, access_level) VALUES "
                      "(:key, :name, :created, :expires, :last_used, "
                      ":permission, :access_level)")
              .withInput(hashedToken)
              .withInput(name)
              .withInput(formattedNow)
              .withInput(formattedExpiry)
              .withInput(formattedNow)
              .withInput(static_cast<int>(scope.permission))
              .withInput(static_cast<int>(scope.accessLevel));

      Error error = connection->execute(query);
      if (error)
         return Unexpected(error);
      transaction.commit();
   }

   validTokens_[hashedToken] = {hashedToken,
                                getTokenIdentity(hashedToken),
                                name,
                                filePath,
                                expiry,
                                now,
                                now,
                                scope,
                                shouldHash,
                                isEphemeral};
   return tokenKey;
}

bool AuthTokenStore::revokeToken(const std::string& name)
{
   auto tokenOptional = findTokenByName(name);
   if (!tokenOptional)
      return false;
   auto& token = tokenOptional.get();
   if (!token.isEphemeral)
   {
      // remove from database
      const auto connection = getConnection_();
      if (!connection)
      {
         LOG_ERROR_MESSAGE("Failed to get database connection");
         return false;
      }
      Query query = connection
                        ->query("DELETE FROM user_service_tokens WHERE "
                                "key = :key")
                        .withInput(token.key);
      Error error = connection->execute(query);
      if (error)
      {
         LOG_ERROR(error);
         return false;
      }
   }
   return validTokens_.erase(token.key);
}

bool AuthTokenStore::isTokenEphemeral(const std::string& name)
{
   auto tokenOptional = findTokenByName(name);
   if (!tokenOptional)
      return false;
   auto& token = tokenOptional.get();
   return token.isEphemeral;
}

const TokenMap& AuthTokenStore::getTokens() { return validTokens_; }

std::string AuthTokenStore::getTokenIdentity(const std::string& token)
{
   return token.substr(0, 4);
}

boost::optional<Token&> AuthTokenStore::findTokenByName(const std::string& name)
{
   for (auto& tokenPair : validTokens_)
   {
      if (tokenPair.second.name == name)
         return tokenPair.second;
   }
   return boost::none;
}

boost::optional<Token&> AuthTokenStore::findToken(const std::string& plainTextToken)
{
   auto tokenIt = validTokens_.find(plainTextToken);
   if (tokenIt == validTokens_.end())
   {
      auto hashedToken = hashToken(plainTextToken);
      if (!hashedToken) {
         LOG_ERROR(hashedToken.error());
         return boost::none;
      }
      tokenIt = validTokens_.find(hashedToken.value());
      if (tokenIt == validTokens_.end())
         return boost::none;
   }
   return tokenIt->second;
}

Result<Token> AuthTokenStore::findTokenInDatabase(FindTokenBy findTokenBy, 
                                                  const std::string& searchValue,
                                                  DatabaseConnection connection)
{
   if (!connection)
   {
      connection = getConnection_();
      if (!connection)
         return Unexpected(
             systemError(boost::system::errc::resource_unavailable_try_again,
                         "Failed to get database connection",
                         ERROR_LOCATION));
   }
   std::string key;
   std::string tokenName;
   std::string created;
   std::string expires;
   std::string lastUsed;
   int permission;
   int accessLevel;
   auto queryString =
       std::string("SELECT key, name, created, expires, last_used, "
                   "permission, access_level FROM user_service_tokens WHERE ");

   auto searchValueString = searchValue;
   switch (findTokenBy)
   {
   case FindTokenBy::Name:
      queryString += "name = :name";
      break;
   case FindTokenBy::PlainTextToken:
      const auto hashedKey = hashToken(searchValue);
      if (!hashedKey)
         return Unexpected(hashedKey.error());
      searchValueString = hashedKey.value();
      queryString += "key = :key";
      break;
   }

   Query query = connection->query(queryString)
                     .withInput(searchValueString)
                     .withOutput(key)
                     .withOutput(tokenName)
                     .withOutput(created)
                     .withOutput(expires)
                     .withOutput(lastUsed)
                     .withOutput(permission)
                     .withOutput(accessLevel);
   Error error = connection->execute(query);
   if (error)
      return Unexpected(error);

   // return an empty token if the token doesn't exist
   if (key.empty())
      return Token();

   Scope scope;
   scope.permission = static_cast<Permission>(permission);
   scope.accessLevel = static_cast<AccessLevel>(accessLevel);

   ptime createdTime;
   ptime expiresTime;
   ptime lastUsedTime;

   if (!date_time::parseUtcTimeFromIso8601String(expires, &expiresTime))
      return Unexpected(systemError(
          boost::system::errc::invalid_argument,
          "Failed to parse expiry time for token named: " + tokenName,
          ERROR_LOCATION));
   // Retrieving the created time and last used time is best effort as they
   // aren't required for the token to be valid.
   if (!date_time::parseUtcTimeFromIso8601String(created, &createdTime))
      LOG_WARNING_MESSAGE("Failed to parse created time for token named: " +
                          tokenName);
   if (!date_time::parseUtcTimeFromIso8601String(lastUsed, &lastUsedTime))
      LOG_WARNING_MESSAGE("Failed to parse last used time for token named: " +
                          tokenName);

   return Token{key,
                getTokenIdentity(key),
                tokenName,
                "",
                expiresTime,
                lastUsedTime,
                createdTime,
                scope,
                true,
                false};
}

bool AuthTokenStore::validateToken(const std::string& plainTextToken,
                               Scope requestedScope)
{
   auto tokenOptional = findToken(plainTextToken);
   Token token;
   if (!tokenOptional)
   {
      // It's possible the token was added by another server, so check the
      // database
      auto tokenInDatabase =
          findTokenInDatabase(FindTokenBy::PlainTextToken, plainTextToken);
      if (tokenInDatabase)
      {
         token = tokenInDatabase.value();
         if (!token.key.empty())
         {
            // Add the token to the valid tokens map since we didn't find it
            // earlier
            validTokens_[token.key] = token;
         }
      }
   }
   else
      token = tokenOptional.get();

   if (token.key.empty())
      return false;

   const auto requestedPermission = requestedScope.permission;
   if (requestedPermission > token.scope.permission)
      return false;

   const auto requestedAccessLevel = requestedScope.accessLevel;
   if (requestedAccessLevel > token.scope.accessLevel)
      return false;

   const auto now = second_clock::universal_time();
   if (token.expiry != not_a_date_time && token.expiry < now)
      return false;

   if (!token.isEphemeral)
   {
      // update last used time in database
      const auto connection = getConnection_();
      if (!connection)
      {
         LOG_ERROR_MESSAGE("Failed to get database connection");
         return false;
      }
      std::string formattedDate =
          date_time::format(now, date_time::kIso8601Format);
      Query query = connection
                        ->query("UPDATE user_service_tokens SET "
                                "last_used = :last_used WHERE key = :key")
                        .withInput(formattedDate)
                        .withInput(token.key);
      Error error = connection->execute(query);
      if (error)
      {
         LOG_ERROR(error);
      }
   }
   token.lastUsed = now;

   return true;
}

Error AuthTokenStore::loadTokensFromConnection()
{
   /* 
   We load all of the tokens from the database on startup.
   There shouldn't ever be too many tokens, so this should be fine.
   */
   const auto connection = getConnection_();
   if (!connection)
      return systemError(boost::system::errc::resource_unavailable_try_again,
                         "Failed to get database connection",
                         ERROR_LOCATION);

   Query query =
       connection->query("SELECT key, name, created, expires, last_used, "
                         "access_level, permission FROM user_service_tokens");
   Rowset rows;
   Error error = connection->execute(query, rows);
   if (error)
      return error;

   for (const auto& row : rows)
   {
      const auto key = row.get<std::string>(TokenColumn::KEY);
      const auto name = row.get<std::string>(TokenColumn::NAME);
      const auto permission = static_cast<Permission>(row.get<int>(TokenColumn::PERMISSION));
      const auto accessLevel = static_cast<AccessLevel>(row.get<int>(TokenColumn::ACCESS_LEVEL));
      ptime created;
      ptime expiry;
      ptime lastUsed;

      const auto createdString = row.get<std::string>(TokenColumn::CREATED);
      const auto expiryString = row.get<std::string>(TokenColumn::EXPIRES);
      const auto lastUsedString = row.get<std::string>(TokenColumn::LAST_USED);

      if (!date_time::parseUtcTimeFromIso8601String(expiryString, &expiry))
      {
         LOG_ERROR_MESSAGE("Failed to parse expiry time for token named: " +
                           name);
         continue;
      }
      // Retrieving the created time and last used time is best effort as they 
      // aren't required for the token to be valid.
      if (!date_time::parseUtcTimeFromIso8601String(createdString, &created))
      {
         LOG_WARNING_MESSAGE("Failed to parse created time for token named: " +
                             name);
      }
      if (!date_time::parseUtcTimeFromIso8601String(lastUsedString, &lastUsed))
      {
         LOG_WARNING_MESSAGE(
             "Failed to parse last used time for token named: " + name);
      }

      const auto identity = getTokenIdentity(key);

      Scope scope;
      scope.permission = permission;
      scope.accessLevel = accessLevel;

      validTokens_[key] = {key,
                           identity,
                           name,
                           "",
                           expiry,
                           lastUsed,
                           created,
                           scope,
                           true,
                           false};
   }
   return Success();
}

Error AuthTokenStore::tokenExistsError(const Token& token)
{
   Error systemError(boost::system::errc::file_exists,
                     "Token already exists",
                     ERROR_LOCATION);
   systemError.addProperty("token", token.key);
   return systemError;
}

} // namespace user_service
} // namespace server
} // namespace rstudio
