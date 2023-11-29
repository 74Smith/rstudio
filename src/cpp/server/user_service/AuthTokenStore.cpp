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

Error AuthTokenStore::generateToken(std::string* out_token)
{
   std::vector<unsigned char> token;
   Error error = system::crypto::random(24, token);
   if (error)
      return error;
   std::string randomToken = std::string(token.begin(), token.end());
   std::string base64Token;
   error = system::crypto::base64Encode(token.data(), token.size(), base64Token);
   if (error)
      return error;
   
   *out_token = base64Token;
   return Success();
}

boost::optional<std::string> AuthTokenStore::hashToken(const std::string& plainTextToken)
{
   std::string hashedToken;

   Error error = system::crypto::sha256(plainTextToken, &hashedToken);
   if (error)
   {
      LOG_ERROR(error);
      return boost::none;
   }
   std::string base64Token;
   error = system::crypto::base64Encode(
       reinterpret_cast<const unsigned char*>(hashedToken.c_str()),
       hashedToken.size(),
       base64Token);
   if (error)
   {
      LOG_ERROR(error);
      return boost::none;
   }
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

bool AuthTokenStore::addValidToken(const std::string& plainTextToken,
                               const std::string& name,
                               Scope scope,
                               ptime expiry,
                               bool shouldHash,
                               bool isEphemeral,
                               const std::string& filePath)
{
   if (findToken(plainTextToken))
      return false;

   if(findTokenByName(name))
      return false;

   if (!shouldHash && !isEphemeral)
   {
      LOG_ERROR_MESSAGE("Cannot add a non-hashed, non-ephemeral token");
      return false;
   }

   auto token = plainTextToken;
   if (shouldHash)
   {
      const auto hashedToken = hashToken(plainTextToken);
      if (!hashedToken)
         return false;
      token = hashedToken.get();
   }
   const auto now = second_clock::universal_time();

   if (!isEphemeral)
   {
      const auto connection = getConnection_();
      if (!connection)
      {
         LOG_ERROR_MESSAGE("Failed to get database connection");
         return false;
      }
      // insert into database
      const auto formattedNow =
          date_time::format(now, date_time::kIso8601Format);
      const auto formattedExpiry =
          date_time::format(expiry, date_time::kIso8601Format);
      Query query =
          connection
              ->query("INSERT INTO user_service_tokens (key, name, created, "
                      "expires, last_used, permission, access_level) VALUES "
                      "(:key, :name, :created, :expires, :last_used, :permission, :access_level)")
              .withInput(token)
              .withInput(name)
              .withInput(formattedNow)
              .withInput(formattedExpiry)
              .withInput(formattedNow)
              .withInput(static_cast<int>(scope.permission))
              .withInput(static_cast<int>(scope.accessLevel));

      Error error = connection->execute(query);

      if (error)
      {
         LOG_ERROR(error);
         return false;
      }
   }

   validTokens_[token] = {token,
                          getTokenIdentity(token),
                          name,
                          filePath,
                          expiry,
                          now,
                          now,
                          scope,
                          shouldHash,
                          isEphemeral};
   return true;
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

boost::optional<std::string> AuthTokenStore::getTokenHash(const std::string& plainTextToken)
{
   auto tokenIt = checkedTokens_.find(plainTextToken);
   if (tokenIt != checkedTokens_.end())
      return getTokenIdentity(plainTextToken) + tokenIt->second;

   auto hashedToken = hashToken(plainTextToken);
   if (!hashedToken)
      return boost::none;

   checkedTokens_[plainTextToken] = hashedToken.get();
   return hashedToken.get();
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
      if (!hashedToken)
         return boost::none;
      tokenIt = validTokens_.find(hashedToken.get());
      if (tokenIt == validTokens_.end())
         return boost::none;
   }
   return tokenIt->second;
}

bool AuthTokenStore::validateToken(const std::string& plainTextToken,
                               Scope requestedScope)
{
   auto tokenOptional = findToken(plainTextToken);
   if (!tokenOptional)
      return false;

   auto& token = tokenOptional.get();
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
      std::string formattedDate = date_time::format(now, date_time::kIso8601Format);
      Query query =
          connection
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

} // namespace user_service
} // namespace server
} // namespace rstudio
