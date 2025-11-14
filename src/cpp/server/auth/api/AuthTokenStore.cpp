/*
 * AuthTokenStore.cpp
 *
 * Copyright (C) 2024 by Posit Software, PBC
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

#include <server/auth/api/AuthTokenStore.hpp>

#include <boost/algorithm/string.hpp>

#include <core/Database.hpp>
#include <core/DateTime.hpp>
#include <core/system/Crypto.hpp>

#include <shared_core/system/Crypto.hpp>

#include "../../user_service/NssConfig.hpp"

#include <server/ServerOptionsOverlay.hpp>

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace boost::posix_time;

namespace rstudio {
namespace server {
namespace auth {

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

bool getAuthToken(const http::Request& request, std::string* pApiToken)
{
   // parse token from Authorization header
   const auto authHeader = request.headerValue("Authorization");
   if (authHeader.empty())
      return false;

   std::vector<std::string> bearerParts;
   boost::split(bearerParts, authHeader, boost::is_any_of(" "));

   if (bearerParts.size() != 2 || bearerParts[0] != "Bearer")
      return false;

   *pApiToken = bearerParts[1];
   return true;
}

bool AuthTokenStore::validateRequest(const http::Request& request, const ApiTokenType apiTokenType)
{
   std::string requestToken;
   if (!getAuthToken(request, &requestToken))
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
   return validateToken(requestToken, requestedScope, apiTokenType);
}

bool AuthTokenStore::validateApiRequest(const http::Request& request,
                                        const std::string& usernameParam,
                                        const Permission perm,
                                        const AccessLevel accessLevel, /* user or admin */
                                        bool impersonate, /* user where usernameParam does not match token user (requires super-admin) */
                                        bool requireUser,
                                        std::string* pTokenUser,
                                        std::string* pRequestUser)
{
   std::string username = usernameParam;

   std::string requestToken;
   if (!getAuthToken(request, &requestToken))
   {
      return false;
   }

   Token token;
   if (!validateStoredToken(requestToken, false, &token))
      return false;

   if (token.apiTokenType != ApiTokenType::USER_API &&
       token.apiTokenType != ApiTokenType::ADMIN_API &&
       token.apiTokenType != ApiTokenType::SUPER_ADMIN_API)
      return false; // Don't let user service tokens be used for api requests

   // If this is an admin api request, it requires one of the two admin api tokens
   if (accessLevel == AccessLevel::ADMIN)
   {
      if (token.apiTokenType != ApiTokenType::ADMIN_API &&
          token.apiTokenType != ApiTokenType::SUPER_ADMIN_API)
         return false;
   }

   // If the token only allows read access and the operation requires write
   if (token.scope.permission < perm)
      return false;

   std::string tokenInfo = "name: '" + token.name + "' with access: ";
   if (token.scope.permission == Permission::READ)
      tokenInfo += "read";
   else if (token.scope.permission == Permission::WRITE)
      tokenInfo += "write";
   else
      LOG_ERROR_MESSAGE("Unrecognized permission in validate api request");

   if (perm == Permission::READ)
      tokenInfo += " required access: read";
   else
      tokenInfo += " required access: write";
  
   if (impersonate)
      tokenInfo += "(allows impersonate)";

   if (username.empty())
   {
      if (requireUser && token.username.empty())
      {
         LOG_WARNING_MESSAGE("No user provided either in the api or api token: " + tokenInfo + " in request: " + request.debugInfo());
         return false;
      }
      username = token.username;
   }
   if (token.username == username)
   {
      if (username.empty() && !requireUser)
         LOG_DEBUG_MESSAGE("Api token: " + tokenInfo + " valid for request allowed with no user for: " + request.debugInfo());
      else
         LOG_DEBUG_MESSAGE("Api token: " + tokenInfo + " valid for request with matching user: " + username + " for: " +
                           request.debugInfo());
   }
   else if (token.apiTokenType == ApiTokenType::SUPER_ADMIN_API)
   {
      LOG_INFO_MESSAGE("Super-admin api token: " + tokenInfo + ":" + token.username +
                       (impersonate ? " used to impersonate: " : " used on behalf of: ") + username + " for: " + request.debugInfo());
   }
   else if (token.apiTokenType == ApiTokenType::ADMIN_API)
   {
      if (!impersonate)
      {
         if (!username.empty())
            LOG_INFO_MESSAGE("Admin api token: " + tokenInfo + ":" + token.username +
                             " used on behalf of: " + username + " for: " + request.debugInfo());
         else
            LOG_INFO_MESSAGE("Admin api token: " + tokenInfo + ":" + token.username +
                             " used for request: " + request.debugInfo());
      }
      else
      {
         LOG_WARNING_MESSAGE("Admin token: " + tokenInfo + " insufficient to impersonate: " + username + " for: " + request.debugInfo());
         return false;
      }
   }
   else
   {
      LOG_WARNING_MESSAGE("Api token: " + tokenInfo + " insufficient to impersonate: " + username + " for: " + request.debugInfo());
      return false;
   }
   *pTokenUser = username;

   // The caller requested an explicit user for this request so validate that user and 
   // return the username to match either the provided one, or the auth-token user.
   if (pRequestUser)
   {
      if (username.empty())
         username = *pTokenUser;

      if (!username.empty())
      {
         core::system::User user;
         Error error = core::system::User::getUserFromIdentifier(username, user);
         if (error)
         {
            error.addProperty("description", "Error finding system account with username: " + username +
                              " for valid api request" + request.debugInfo());
            LOG_ERROR(error);
            return false;
         }
         *pRequestUser = user.getUsername(); // Returning canonical username in case given an alias
      }
      else
         *pRequestUser = "";
   }
   return true;
}

bool shouldHashToken(const std::string& name, const ApiTokenType apiTokenType, bool isEphemeral)
{
   return apiTokenType != ApiTokenType::USER_SERVICE ||
          (!isEphemeral && name != user_service::nss::kNssAdminTokenName && name != user_service::nss::kNssUserTokenName);
}

Result<std::string> AuthTokenStore::addValidToken(const std::string& name,
                                                  Scope scope,
                                                  ptime expiry,
                                                  const std::string& plainTextToken,
                                                  bool shouldHash,
                                                  bool isEphemeral,
                                                  const std::string& filePath,
                                                  ApiTokenType apiTokenType,
                                                  const std::string& username,
                                                  const std::string& tokenHash)
{
   // Need to make sure the token is being added in the right format for the api queries expected.
   // In 2024.04/CC, the lookup would work either way but now it needs to match
   if (shouldHash != shouldHashToken(name, apiTokenType, isEphemeral))
   {
      if (shouldHash)
         LOG_WARNING_MESSAGE("Token added with hashing that is accessed directly by key: " + name);
      else
         LOG_WARNING_MESSAGE("Token added directly, without hashing that is accessible only by hash: " + name);
   }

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
   bool alreadyHashed = false;
   if (tokenKey.empty())
   {
      if (tokenHash.empty())
      {
         auto generatedToken = generateToken();
         if (!generatedToken)
            return Unexpected(generatedToken.error());
         tokenKey = generatedToken.value();
      }
      else
      {
         alreadyHashed = true;
         tokenKey = tokenHash;
      }
   }
   else if (!tokenHash.empty())
   {
      return Unexpected(
          systemError(boost::system::errc::invalid_argument, "Specify only one of tokenHash or token", ERROR_LOCATION));
   }

   // check if token's hash already exists
   const auto existingHashedToken = findTokenByHashedKey(tokenKey);
   if (existingHashedToken)
      return Unexpected(tokenExistsError(existingHashedToken.get(), "key"));

   // or if there's an unhashed token with this key
   const auto existingUnhashedToken = findTokenByUnhashedKey(tokenKey);
   if (existingUnhashedToken)
      return Unexpected(tokenExistsError(existingUnhashedToken.get(), "hash"));

   // check if the token exists by name
   const auto existingTokenByName = findTokenByName(name);
   if (existingTokenByName)
      return Unexpected(tokenExistsError(existingTokenByName.get(), "name"));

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
         return Unexpected(tokenExistsError(token, "name"));
      }
   }
   else
      return Unexpected(existingTokenInDatabase.error());

   if (!alreadyHashed && !shouldHash && !isEphemeral && scope.permission == Permission::WRITE)
   {
      LOG_WARNING_MESSAGE("Returning error");
      return Unexpected(systemError(
          boost::system::errc::invalid_argument,
          "Cannot add unhashed non-ephemeral tokens with write permissions",
          ERROR_LOCATION));
   }

   std::string hashedToken;
   if (shouldHash && !alreadyHashed)
   {
      const auto hashedTokenResult = hashToken(tokenKey);
      if (!hashedTokenResult)
         return Unexpected(hashedTokenResult.error());
      hashedToken = hashedTokenResult.value();
   }
   else
      hashedToken = tokenKey;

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
                      "expires, last_used, permission, access_level, api_token_type, username) VALUES "
                      "(:key, :name, :created, :expires, :last_used, "
                      ":permission, :access_level, :api_token_type, :username)")
              .withInput(hashedToken)
              .withInput(name)
              .withInput(formattedNow)
              .withInput(formattedExpiry)
              .withInput(formattedNow)
              .withInput(static_cast<int>(scope.permission))
              .withInput(static_cast<int>(scope.accessLevel))
              .withInput(static_cast<int>(apiTokenType))
              .withInput(username);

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
                                isEphemeral,
                                apiTokenType,
                                username};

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
   if (token.length() < 4)
   {
      // probably okay to log token if its length is nonsensical
      LOG_DEBUG_MESSAGE("Invalide token length for identity: " + token);
      return std::string();
   }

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

boost::optional<Token&> AuthTokenStore::findTokenByUnhashedKey(const std::string& key)
{
   auto tokenIt = validTokens_.find(key);
   if (tokenIt == validTokens_.end())
      return boost::none;
   return tokenIt->second;
}

boost::optional<Token&> AuthTokenStore::findTokenByHashedKey(const std::string& plainTextToken)
{
   auto hashedToken = hashToken(plainTextToken);
   if (!hashedToken) {
      LOG_ERROR(hashedToken.error());
      return boost::none;
   }
   auto tokenIt = validTokens_.find(hashedToken.value());
   if (tokenIt == validTokens_.end())
      return boost::none;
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
   int apiTokenTypeVal;
   std::string username;
   auto queryString =
       std::string("SELECT key, name, created, expires, last_used, "
                   "permission, access_level, api_token_type, username FROM user_service_tokens WHERE ");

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
                     .withOutput(accessLevel)
                     .withOutput(apiTokenTypeVal)
                     .withOutput(username);
   Error error = connection->execute(query);
   if (error)
      return Unexpected(error);

   // return an empty token if the token doesn't exist
   if (key.empty())
      return Token();

   Scope scope;
   scope.permission = static_cast<Permission>(permission);
   scope.accessLevel = static_cast<AccessLevel>(accessLevel);

   ApiTokenType apiTokenType = static_cast<ApiTokenType>(apiTokenTypeVal);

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

   if (apiTokenType == ApiTokenType::USER_API && !server::getServerBoolOption(kAuthApiEnabled))
   {
      LOG_WARNING_MESSAGE("Found user api token in database but workbench-api-enabled=1 not found in rserver.conf. Enable it or revoke token: " + tokenName);
      return Unexpected(systemError(boost::system::errc::operation_not_supported,
                        "User api tokens disabled: workbench-api-enabled=1 must be added to rserver.conf - not loading token: " +
                        tokenName, ERROR_LOCATION));
   }
   if (apiTokenType == ApiTokenType::ADMIN_API && !server::getServerBoolOption(kAuthAdminApiEnabled))
   {
      LOG_WARNING_MESSAGE("Found admin api token in database but workbench-api-admin-enabled=1 not found in rserver.conf. Enable it or revoke token: " + tokenName);
      return Unexpected(systemError(boost::system::errc::operation_not_supported,
                        "Admin api tokens disabled: workbench-api-admin-enabled=1 must be added to rserver.conf - not loading token: " +
                        tokenName, ERROR_LOCATION));
   }
   if (apiTokenType == ApiTokenType::SUPER_ADMIN_API && !server::getServerBoolOption(kAuthSuperAdminApiEnabled))
   {
      LOG_WARNING_MESSAGE("Found super-admin api token in database but workbench-api-super-admin-enabled=1 not found in rserver.conf. Enable it or revoke token: " + tokenName);
      return Unexpected(systemError(boost::system::errc::operation_not_supported,
                       "Super-admin api tokens disabled: workbench-api-super-admin-enabled=1 must be added to rserver.conf - not loading token: " +
                        tokenName, ERROR_LOCATION));
   }

   return Token{key,
                getTokenIdentity(key),
                tokenName,
                "",
                expiresTime,
                lastUsedTime,
                createdTime,
                scope,
                true,
                false,
                apiTokenType,
                username};
}

bool AuthTokenStore::validateStoredToken(const std::string& plainTextToken, const bool checkUnhashedKey, Token* pToken)
{
   boost::optional<Token&> tokenOptional;

   if (checkUnhashedKey)
   {
      // Nss tokens are stored directly by the key so user-service token lookups need to do this check
      tokenOptional = findTokenByUnhashedKey(plainTextToken);
      if (tokenOptional)
      {
         // make sure it's ok to use the unhashed value - i.e. that it's an nss or ephemeral token, and not trying to
         // use the hash to get in for a hashed-key.
         if (shouldHashToken(tokenOptional->name, tokenOptional->apiTokenType, tokenOptional->isEphemeral))
         {
            LOG_WARNING_MESSAGE("Ignoring attempt to validate a hashed token with it's hash instead of it's original key: " + tokenOptional->name);
            tokenOptional = boost::none;
         }
      }
   }
   if (!tokenOptional)
     tokenOptional = findTokenByHashedKey(plainTextToken);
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

   // Just in case config was reloaded and the test in findTokenInDatabase did not catch it, repeat those tests here
   if (token.apiTokenType == ApiTokenType::USER_API && !server::getServerBoolOption(kAuthApiEnabled))
   {
      LOG_WARNING_MESSAGE("Rejecting valid user token: " kAuthApiEnabled "=1 missing in rserver.conf");
      return false;
   }

   if (token.apiTokenType == ApiTokenType::ADMIN_API && !server::getServerBoolOption(kAuthAdminApiEnabled))
   {
      LOG_WARNING_MESSAGE("Rejecting valid admin token: " kAuthAdminApiEnabled "=1 missing in rserver.conf");
      return false;
   }

   if (token.apiTokenType == ApiTokenType::SUPER_ADMIN_API && !server::getServerBoolOption(kAuthSuperAdminApiEnabled))
   {
      LOG_WARNING_MESSAGE("Rejecting valid super-admin token : " kAuthSuperAdminApiEnabled "=1 missing in rserver.conf");
      return false;
   }

   const auto now = second_clock::universal_time();
   if (token.expiry != not_a_date_time && token.expiry < now)
      return false;

   // Update token's last-used time periodically
   if (!token.isEphemeral && (now - token.expiry) > boost::posix_time::seconds(60))
   {
      // update last used time in database
      const auto connection = getConnection_();
      if (!connection)
      {
         LOG_ERROR_MESSAGE("Failed to get database connection for validating api token");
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

   *pToken = token;
   return true;
}

bool AuthTokenStore::validateToken(const std::string& plainTextToken,
                                   Scope requestedScope,
                                   ApiTokenType tokenType)
{
   Token token;

   // Need checkUnhashedKeys = true for user-service nss tokens and ephemeral tokens (stored in the file)
   if (!validateStoredToken(plainTextToken, tokenType == ApiTokenType::USER_SERVICE, &token))
      return false;

   if (token.apiTokenType != tokenType)
      return false;

   const auto requestedPermission = requestedScope.permission;
   if (requestedPermission > token.scope.permission)
      return false;

   const auto requestedAccessLevel = requestedScope.accessLevel;
   if (requestedAccessLevel > token.scope.accessLevel)
      return false;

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

   // Note: the order of these columns must match the order of the enum values in TokenColumn
   Query query =
       connection->query("SELECT key, name, created, expires, last_used, "
                         "access_level, permission, api_token_type, username FROM user_service_tokens");
   Rowset rows;
   Error error = connection->execute(query, rows);
   if (error)
      return error;

   for (const auto& row : rows)
   {
      const auto key = row.get<std::string>(TokenColumn::KEY);
      const auto name = row.get<std::string>(TokenColumn::NAME);
      ptime created;
      ptime expiry;
      ptime lastUsed;

      const auto createdString = row.get<std::string>(TokenColumn::CREATED);
      const auto expiryString = row.get<std::string>(TokenColumn::EXPIRES);
      const auto lastUsedString = row.get<std::string>(TokenColumn::LAST_USED);
      const auto accessLevel = static_cast<AccessLevel>(row.get<int>(TokenColumn::ACCESS_LEVEL));
      const auto permission = static_cast<Permission>(row.get<int>(TokenColumn::PERMISSION));
      const auto apiTokenType = static_cast<ApiTokenType>(row.get<int>(TokenColumn::API_TOKEN_TYPE));
      std::string username;
      if (row.get_indicator(TokenColumn::USERNAME) != soci::i_null)
         username = row.get<std::string>(TokenColumn::USERNAME);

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
                           false,
                           apiTokenType,
                           username};
   }

   return Success();
}

Error AuthTokenStore::tokenExistsError(const Token& token, const std::string& keyName)
{
   Error systemError(boost::system::errc::file_exists,
                     "Token already exists with that " + keyName,
                     ERROR_LOCATION);
   systemError.addProperty("token", token.key);
   systemError.addProperty("by", keyName);
   return systemError;
}

} // namespace auth
} // namespace server
} // namespace rstudio
