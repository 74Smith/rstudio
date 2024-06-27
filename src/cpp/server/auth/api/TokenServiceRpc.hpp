/*
 * TokenServiceRpc.hpp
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

#ifndef TOKEN_SERVICE_RPC
#define TOKEN_SERVICE_RPC

#include <core/http/AsyncConnection.hpp>

#include <server/auth/api/IAuthTokenStore.hpp>
#include <server/auth/api/TokenService.hpp>

namespace rstudio {
namespace server {
namespace auth {
namespace api {

/**
 * @brief Generates a new token for the user.
 *
 * @param pConnection The connection to respond to.
 * @param tokenStore The token store to use.
 *
 * This function is a handler for a json rpc request to the server for
 * generating a new token for the user service. It adds the generated
 * token to the token store, and responds with the token. 
 * 
 * The request should be of the form:
 * {
 *    "method":"/api/auth/generate_token",
 *    "params":[{
 *                "name"    : string,
 *                "api_token_type" : string, (one of: user, admin, super-admin, user-service)
 *                "username" : string,
 *                "permission"   : "WRITE"|"READ",
 *                "access_level": "USER"|"ADMIN",
 *                "duration": int (days),
 *                "force": boolean (optional) (default: false)
 *             }]
 * }
 *
 * The response will be of the form:
 * {
 *   "result": boolean,
 *   "token": string,
 * }
 *
 */
void generateTokenHandler(boost::shared_ptr<core::http::AsyncConnection> pConnection, IAuthTokenStore& tokenStore);

/**
 * @brief Lists all tokens for the user.
 *
 * @param pConnection The connection to respond to.
 * @param tokenStore The token store to use.
 *
 * This function is a handler for a json rpc request to the server for listing
 * all tokens for the user service. It responds with a list of all tokens
 * currently in the user token store.
 *
 * The request should be of the form:
 * {
 *   "method":"/api/auth/list_tokens",
 *   "params":[]
 * }
 *
 * The response will be of the form:
 * {
 *   "result": boolean,
 *   "tokens": [
 *    {
 *       "name": string,
 *       "token": string,
 *       "permission": "WRITE"|"READ",
 *       "access_level": "USER"|"ADMIN",
 *       "created": string (ISO 8601 date),
 *       "expires": string (ISO 8601 date),
 *       "last_used": string (ISO 8601 date),
 *       "path": string (optional, if the token was read from a file)
 *    }
 *  ]
 * }
 *
 * Note that the token returned is a scrubbed key that only shows the first four
 * characters of the token for identification purposes.
 */
void listTokensHandler(boost::shared_ptr<core::http::AsyncConnection> pConnection, IAuthTokenStore& tokenStore);

/**
 * @brief Revokes a token for the user.
 * 
 * @param pConnection The connection to respond to.
 * @param tokenStore The token store to use.
 * 
 * This function is a handler for a json rpc request to the server for revoking
 * a token for the user service. It removes the token from the token store and
 * the database. If the token is ephemeral, no action will be taken.
 * 
 * The request should be of the form:
 * {
 *    "method":"/api/auth/revoke_token",
 *    "params":[{
 *               "name" : string
 *              }]
 * }
 * 
 * Or, to revoke all tokens, simply pass an empty array as the params:
 * {
 *   "method":"/api/auth/revoke_token",
 *   "params":[]
 * }
 * 
 * The response will return the tokens that were successfully revoked, if any:
 * {
 *  "result": boolean,
 *  "revoked": [string]
 * }
 * 
*/
void revokeTokenHandler(boost::shared_ptr<core::http::AsyncConnection> pConnection, IAuthTokenStore& tokenStore);

core::Error initialize();

} // namespace api
} // namespace auth
} // namespace server
} // namespace rstudio

#endif // TOKEN_SERVICE_RPC
