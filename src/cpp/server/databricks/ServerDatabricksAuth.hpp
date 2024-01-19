/*
 * ServerDatabricksAuth.hpp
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

#ifndef SERVER_DATABRICKS_AUTH_HPP
#define SERVER_DATABRICKS_AUTH_HPP

#include <core/Database.hpp>
#include <core/http/AsyncConnection.hpp>

namespace rstudio {
namespace server {
namespace databricks {

// Whether the feature is enabled.
bool enabled();

// RPC handler for querying available Databricks instances, if any, from the
// homepage.
void handleListDatabricksInstances(const std::string& username,
                                   const core::http::Request& request,
                                   core::http::Response* pResponse,
                                   boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

bool getDatabricksInstanceScopes(const std::string& instanceUrl,
                                 std::string* pScopes);

core::Error initialize();
bool reloadConfiguration();

} // namespace databricks
} // namespace server
} // namespace rstudio

#endif // SERVER_DATABRICKS_AUTH_HPP
