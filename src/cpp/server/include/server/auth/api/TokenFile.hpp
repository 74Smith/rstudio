/*
 * TokenFile.hpp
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

#ifndef TOKEN_FILE_READER
#define TOKEN_FILE_READER

#include <shared_core/Error.hpp>
#include <core/Result.hpp>

#include <server/auth/api/IAuthTokenStore.hpp>

namespace rstudio {
namespace server {
namespace auth {
namespace api {

/**
 * @brief Reads a token from a file, validates it, and stores it in the
 * token store as an ephemeral token with the provided name and scope.
 * 
 * @param tokenPath The path to the file containing the token.
 * @param name The name of the token.
 * @param scope The scope of the token.
 * @param tokenStore The token store where the token will be added.
 * @return core::Error An Error object indicating success or failure.
 */
core::Error addToken(std::string tokenPath,
                     std::string name,
                     Scope scope,
                     IAuthTokenStore& tokenStore);


/**
 * @brief Validates a token string read from a file.
 * 
 * @param token The token string to validate.
 * @return core::Error An Error object indicating anyy validation
 * errors that occurred, or Success if the token is valid.
 */
core::Error validateTokenString(std::string token);


/**
 * @brief Reads a token from a file and stores it in the provided string.
 * 
 * @param pToken Pointer to a string where the token will be stored.
 * @param tokenPath Path to the token file.
 * @return core::Result<std::string> A Result object containing the token string or a core::Error
 */
core::Result<std::string> readTokenFile(const std::string tokenPath);

/**
 * @brief Writes a token to a file.
 * 
 * @param tokenPath Path to the token file.
 * @param token The token string to write.
 * @param scope The scope of the token.
 * @param force Whether to overwrite an existing token file
 * @return core::Error An Error object indicating success or failure.
 */
core::Error writeNewTokenFile(const std::string& tokenPath,
                              const std::string& token,
                              const Scope& scope,
                              bool force = false);

} // namespace api
} // namespace auth
} // namespace server
} // namespace rstudio

#endif // TOKEN_FILE_READER
