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

#ifndef SERVER_EXTERNAL_APP_ROLES
#define SERVER_EXTERNAL_APP_ROLES

#include <shared_core/Error.hpp>

#include "AppRoles.hpp"

namespace rstudio {
namespace server {
namespace external_apps {


/** 
 * @brief Retrieves the app roles store.
 */
IAppRolesStore& appRolesStore();

/**
 * @brief Initializes the external app roles RPC handlers.
 * 
 * @return core::Error An Error object indicating success or failure.
 */
core::Error initialize();

} // namespace external_apps
} // namespace server
} // namespace rstudio

#endif
