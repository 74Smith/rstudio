/*
 * AppRolesRpc.hpp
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

#ifndef EXTERNAL_APP_ROLES_RPC
#define EXTERNAL_APP_ROLES_RPC

#include <core/http/AsyncConnection.hpp>

#include "AppRoles.hpp"

namespace rstudio {
namespace server {
namespace external_apps {

/**
 * @brief Handles a request to get the roles assigned to a user for a given app.
 *
 * @param username The username of the user to get the roles for.
 * @param pConnection The connection to respond to.
 * @param store The store to retrieve the roles from.
 *
 * This function is a handler for a json rpc request to the server
 * to get the roles assigned to a user for a given app.
 *
 * The request should be of the form:
 *  {
 *    "method": "/external_apps/get_roles",
 *    "params": [
 *      {
 *        "username": string (optional),
 *        "app_name": string (optional),
 *      }
 *    ]
 *  }
 * 
 * The response will be of the form:
 * {
 *   "result": boolean,
 *   "roles":
 *     {
 *       ["app_name"]:
 *         {
 *          ["account_name"]: [
 *             {
 *               "role_name": string,
 *               "is_default": boolean
 *             }
 *           ]
 *         }
 *     }
 * }
 */
void getRolesHandler(const std::string& username,
                     boost::shared_ptr<core::http::AsyncConnection> pConnection,
                     IAppRolesStore& store);

/**
 * @brief Handles a request to set the roles assigned to a user for a given app and account.
 * 
 * @param username The username of the user to set the roles for.
 * @param pConnection The connection to respond to.
 * @param store The store to set the roles in.
 * 
 * This function is a handler for a json rpc request to the server
 * to set the roles assigned to a user for a given app and account.
 * 
 * The request should be of the form:
 * {
 *   "method": "/external_apps/set_roles",
 *   "params": [
 *     {
 *       "username": string (optional),
 *       "app_name": string,
 *       "account_name": string,
 *       "roles": [string]
 *       ]
 *     }
 *   ]
 * }
 * 
 * The response will be of the form:
 * {
 *   "result": boolean,
 * }
 * 
 */
void setAccountRolesHandler(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    IAppRolesStore& store);


/**
 * @brief Handles a request to add a role to a user for a given app.
 * 
 * @param username The username of the user to add the role to.
 * @param pConnection The connection to respond to.
 * @param store The store to add the role to.
 * 
 * This function is a handler for a json rpc request to the server
 * to add a role to a user for a given app.
 * 
 * The request should be of the form:
 * 
 * {
 *   "method": "/external_apps/add_role",
 *   "params": [
 *     {
 *       "username": string (optional),
 *       "app_name": string,
 *       "role_name": string,
 *       "account_name": string,
 *       "is_default": boolean (optional, defaults to false)
 *     }
 *   ]
 * }
 * 
 * The response will be of the form:
 * The response will be of the form:
 * {
 *   "result": boolean,
 * }
 * 
 */
void addRoleHandler(const std::string& username,
                    boost::shared_ptr<core::http::AsyncConnection> pConnection,
                    IAppRolesStore& store);

/**
 * @brief Handles a request to remove a role from a user for a given app.
 * 
 * @param username The username of the user to remove the role from.
 * @param pConnection The connection to respond to.
 * @param store The store to remove the role from.
 * 
 * This function is a handler for a json rpc request to the server
 * to remove a role from a user for a given app.
 * 
 * The request should be of the form:
 * {
 *   "method": "/external_apps/remove_role",
 *   "params": [
 *     {
 *       "username": string (optional),
 *       "app_name": string,
 *       "role_name": string,
 *       "account_name": string,
 *     }
 *   ]
 * }
 * 
 * The response will be of the form:
 * {
 *   "result": boolean,
 * }
 * 
 */
void removeRoleHandler(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    IAppRolesStore& store);

} // namespace external_apps
} // namespace server
} // namespace rstudio

#endif
