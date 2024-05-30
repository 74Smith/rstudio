/*
 * ServerAppRoles.cpp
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

#include "ServerAppRoles.hpp"

#include "AppRolesRpc.hpp"
#include "AppRoles.hpp"

#include <server_core/ServerDatabase.hpp>
#include <server/session/ServerSessionRpc.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace external_apps {

IAppRolesStore& appRolesStore()
{
   static const auto getConnection = []()
   { return server_core::database::getConnection(); };
   static AppRolesStore store(getConnection);
   return store;
}

Error initialize()
{
   session_rpc::addHttpProxyHandler(
       "/external_apps/get_roles",
       [](const std::string& username,
          boost::shared_ptr<core::http::AsyncConnection> pConnection)
       { return getRolesHandler(username, pConnection, appRolesStore()); });

   session_rpc::addHttpProxyHandler(
       "/external_apps/set_roles",
       [](const std::string& username,
          boost::shared_ptr<core::http::AsyncConnection> pConnection) {
          return setInstanceRolesHandler(username, pConnection, appRolesStore());
       });

   session_rpc::addHttpProxyHandler(
       "/external_apps/add_role",
       [](const std::string& username,
          boost::shared_ptr<core::http::AsyncConnection> pConnection)
       { return addRoleHandler(username, pConnection, appRolesStore()); });

   session_rpc::addHttpProxyHandler(
       "/external_apps/remove_role",
       [](const std::string& username,
          boost::shared_ptr<core::http::AsyncConnection> pConnection)
       { return removeRoleHandler(username, pConnection, appRolesStore()); });

   return Success();
}

} // namespace external_apps
} // namespace server
} // namespace rstudio
