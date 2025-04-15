/*
 * IAuthTokenStore.hpp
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

#ifndef AUTH_TOKEN_STORE_INTERFACE
#define AUTH_TOKEN_STORE_INTERFACE

#include <unordered_map>
#include <functional>

#include <boost/optional.hpp>

#include <core/Result.hpp>
#include <core/Database.hpp>
#include <core/http/Request.hpp>
#include <shared_core/Error.hpp>

#include <server/auth/api/AuthToken.hpp>

using namespace rstudio::server::auth::api;

namespace rstudio {
namespace server {
namespace auth {
namespace api {

/**
 * @brief The columns of the token table
 * 
 * Used to index into the results of a query
 * to the token table in the database.
*/
enum TokenColumn
{
   KEY,
   NAME,
   CREATED,
   EXPIRES,
   LAST_USED,
   ACCESS_LEVEL,
   PERMISSION,
   API_TOKEN_TYPE,
   USERNAME
};


/* In memory cache a map of Tokens keyed on the hashed key of the token */
typedef std::unordered_map<std::string, Token> TokenMap;
/* In memory cache of Tokens to prevent running the hashing algorithm on every check, maps plain text keys to hashed keys */
typedef std::unordered_map<std::string, std::string> TokenCacheMap;

class IAuthTokenStore
{
 public:
   /**
    * @brief Validates a request
    *
    * @param request The request to validate
    * @param apiTokenType The type of token, defaulting to the user service that uses this method with the default.
    * @return bool True if the request is valid, false otherwise
    *
    * Validates a request by checking the Authorization header for a valid token
    * and comparing the scope of the token to the scope of the request and the
    * expiry of the token. If the token is valid, the last used time of the
    * token is updated.
    */
   virtual bool validateRequest(const core::http::Request& request,
                                const ApiTokenType apiTokenType = ApiTokenType::USER_SERVICE) = 0;

   /** For validating workbench-api requests */
   virtual bool validateApiRequest(const core::http::Request& request,
                                   const std::string& username,
                                   const Permission readWrite,
                                   const AccessLevel accessLevel, /* user, admin */
                                   bool impersonate, /* for user requests to act as others */
                                   bool requireUser, /* require a valid username or token.username */
                                   std::string* pTokenName,
                                   std::string* pRequestName = nullptr) = 0;

   /**
    * @brief Adds a valid token to the token store
    *
    * @param name The unique name of the token
    * @param scope The scope of the token
    * @param expiry The expiry of the token
    * @param plainTextToken The plain text token to add. If empty, a token will
    * be generated.
    * @param shouldHash Whether to hash the token before adding it to the token
    * store. If false, the token will be added as an unhashed token (only valid for ephemeral tokens).
    * @param isEphemeral Whether the token is ephemeral or not.
    * @param filePath The path to the file where the token is stored, if any that's not stored in the db.
    * @param apiTokenType Describes what the token is for - user service, user api key, admin api key etc.
    * @param username Optional owner of the token, used for enforcing access permissions for api keys
    * 
    * @return core::Result<std::string> A Result object containing the token string or a core::Error.
    * If the token already exists, the existing token will be returned in an error property named "token".
    *
    * Ephemeral tokens are not persisted to the database. They are only stored
    * in memory and are removed when the server is restarted. Non-ephermeral
    * tokens are not allowed to be added as unhashed tokens.
    */
   virtual core::Result<std::string> addValidToken(const std::string& name,
                                                   Scope scope,
                                                   boost::posix_time::ptime expiry,
                                                   const std::string& plainTextToken = std::string(),
                                                   bool shouldHash = true,
                                                   bool isEphemeral = false,
                                                   const std::string& filePath = std::string(),
                                                   const ApiTokenType apiTokenType  = ApiTokenType::USER_SERVICE,
                                                   const std::string& username = std::string(),
                                                   const std::string& tokenHash = std::string()) = 0;

   /**
    * @brief Revokes a token
    *
    * @param plainTextToken The plain text token to revoke
    * @return bool True if the token was revoked, false otherwise
    *
    * Revokes a token by removing it from the token store and the database.
    */
   virtual bool revokeToken(const std::string& name) = 0;

   /**
    * @brief Checks if a token is ephemeral
    *
    * @param name The name of the token
    * @return bool True if the token is ephemeral, false otherwise
    *
    * Checks if a token is ephemeral by checking the token store.
    */
   virtual bool isTokenEphemeral(const std::string& name) = 0;

   /**
    * @brief Gets all tokens
    *
    * @return const TokenMap& A map of all tokens
    */
   virtual const TokenMap& getTokens() = 0;

   /**
    * @brief Validates the token string to see if it's a valid token in the database. 
    * If the use case requires direct use of keys, without hashing, set checkUnhashedKeys = true
    *
    * @return bool True if the token value. The pToken param is only populated if true is returned;
    */
   virtual bool validateStoredToken(const std::string& plainTextToken, const bool checkUnhashedKeys, Token* pToken) = 0;
};

} // namespace api
} // namespace auth
} // namespace server
} // namespace rstudio

#endif // AUTH_TOKEN_STORE_INTERFACE
