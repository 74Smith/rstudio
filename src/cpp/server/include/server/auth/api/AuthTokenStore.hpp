/*
 * AuthTokenStore.hpp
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

#ifndef AUTH_TOKEN_STORE
#define AUTH_TOKEN_STORE

#include <unordered_map>
#include <functional>

#include <boost/optional.hpp>

#include <core/Result.hpp>
#include <core/Database.hpp>
#include <core/http/Request.hpp>
#include <shared_core/Error.hpp>

#include <server/auth/api/IAuthTokenStore.hpp>

namespace rstudio {
namespace server {
namespace auth {
namespace api {

class AuthTokenStore : public IAuthTokenStore
{
 public:
   /**
    * @brief Generates a token
    * 
    * @return core::Result<std::string> The generated token or an error if one occurred
    * 
    * Generates a token and stores it in out_token.
   */
   static core::Result<std::string> generateToken();

   /**
    * @brief Hashes a token
    *
    * @param plainTextToken The token to hash
    * @return core::Result<std::string> The hashed token or an error if one occurred
    * 
    * Hashes a token using the SHA256 algorithm. The hashed token is made up
    * of the key identifier (the first 4 characters of the plain text token) and
    * the hashed key (the SHA256 hash of the plain text token).
    * 
    */
   static core::Result<std::string> hashToken(const std::string& plainTextToken);

   /**
    * @brief Constructs a AuthTokenStore
    * 
    * @param getConnection A function that returns a connection to the database
    * 
   */
   AuthTokenStore(core::database::DatabaseConnectionFactory getConnection);

   virtual bool validateRequest(const core::http::Request& request,
                                const ApiTokenType apiTokenType = ApiTokenType::USER_SERVICE) override;

   virtual bool validateApiRequest(const core::http::Request& request,
                                   const std::string& username,
                                   const Permission readWrite,
                                   const AccessLevel accessLevel, /* user, admin */
                                   bool impersonate, /* for user requests to act as others */
                                   bool requireUser, /* require either a username or token username */
                                   std::string* pTokenName,
                                   std::string* pRequestName = nullptr) override;

   virtual core::Result<std::string> addValidToken(const std::string& name,
                                                   Scope scope,
                                                   boost::posix_time::ptime expiry,
                                                   const std::string& plainTextToken = std::string(),
                                                   bool shouldHash = true,
                                                   bool isEphemeral = false,
                                                   const std::string& filePath = std::string(),
                                                   ApiTokenType apiTokenType = ApiTokenType::USER_SERVICE,
                                                   const std::string& username = std::string(),
                                                   const std::string& tokenHash = std::string()) override;

   virtual bool revokeToken(const std::string& name) override;

   virtual bool isTokenEphemeral(const std::string& name) override;

   virtual const TokenMap& getTokens() override;

   virtual bool validateStoredToken(const std::string& plainTextToken, bool checkForUnhashed, Token* pToken) override;

 private:
   enum class FindTokenBy
   {
      Name,
      PlainTextToken
   };

   static std::string getTokenIdentity(const std::string& token);
   boost::optional<Token&> findTokenByHashedKey(const std::string& hashedTokenText);
   boost::optional<Token&> findTokenByUnhashedKey(const std::string& unhashedTokenText);
   boost::optional<Token&> findTokenByName(const std::string& name);
   core::Result<Token>
   findTokenInDatabase(FindTokenBy findTokenBy,
                       const std::string& searchValue,
                       core::database::DatabaseConnection connection = nullptr);
   bool validateToken(const std::string& plainTextToken, Scope scope, const ApiTokenType apiTokenType = ApiTokenType::USER_SERVICE);
   core::Error loadTokensFromConnection();
   core::Error tokenExistsError(const Token& token, const std::string& keyName);
   core::database::DatabaseConnectionFactory getConnection_;
   TokenMap validTokens_;
   TokenCacheMap checkedTokens_;
};

IAuthTokenStore& tokenStore();

} // namespace api
} // namespace auth
} // namespace server
} // namespace rstudio

#endif // AUTH_TOKEN_STORE
