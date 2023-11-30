/*
 * AuthTokenStore.hpp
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

#ifndef AUTH_TOKEN_STORE
#define AUTH_TOKEN_STORE

#include <unordered_map>
#include <functional>

#include <boost/optional.hpp>

#include <core/Database.hpp>
#include <core/http/Request.hpp>
#include <shared_core/Error.hpp>

#include "IAuthTokenStore.hpp"

namespace rstudio {
namespace server {
namespace user_service {

class AuthTokenStore : public IAuthTokenStore
{
 public:
   /**
    * @brief Generates a token
    * 
    * @param out_token The token to generate
    * @return core::Error An error if one occurred
    * 
    * Generates a token and stores it in out_token.
   */
   static core::Error generateToken(std::string* out_token);

   /**
    * @brief Hashes a token
    *
    * @param plainTextToken The token to hash
    * @return boost::optional<std::string> The hashed token (boost::none if an
    * error prevented the function from completing)
    * 
    * Hashes a token using the SHA256 algorithm. The hashed token is made up
    * of the key identifier (the first 4 characters of the plain text token) and
    * the hashed key (the SHA256 hash of the plain text token).
    * 
    */
   static boost::optional<std::string> hashToken(const std::string& plainTextToken);

   /**
    * @brief Constructs a AuthTokenStore
    * 
    * @param getConnection A function that returns a connection to the database
    * 
   */
   AuthTokenStore(DatabaseConnectionFactory getConnection);

   virtual bool validateRequest(const core::http::Request& request) override;

   virtual bool addValidToken(const std::string& plainTextToken,
                      const std::string& name,
                      Scope scope,
                      boost::posix_time::ptime expiry,
                      bool shouldHash = true,
                      bool isEphemeral = false,
                      const std::string& filePath = std::string()) override;

   virtual bool revokeToken(const std::string& name) override;

   virtual bool isTokenEphemeral(const std::string& name) override;

   virtual const TokenMap& getTokens() override;

 private:
   static std::string getTokenIdentity(const std::string& token);
   boost::optional<std::string> getTokenHash(const std::string& plainTextToken);
   boost::optional<Token&> findToken(const std::string& plainTextToken);
   boost::optional<Token&> findTokenByName(const std::string& name);
   bool validateToken(const std::string& plainTextToken, Scope scope);
   core::Error loadTokensFromConnection();
   DatabaseConnectionFactory getConnection_;
   TokenMap validTokens_;
   TokenCacheMap checkedTokens_;
};

} // namespace user_service
} // namespace server
} // namespace rstudio

#endif // AUTH_TOKEN_STORE
