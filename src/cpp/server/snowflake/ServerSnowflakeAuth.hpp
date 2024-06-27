/*
 * ServerSnowflakeAuth.hpp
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

#ifndef SERVER_SNOWFLAKE_AUTH_HPP
#define SERVER_SNOWFLAKE_AUTH_HPP

#include <core/Database.hpp>
#include <core/http/AsyncConnection.hpp>

#include "SnowflakeApiClient.hpp"

namespace rstudio {
namespace server {
namespace snowflake {

// RPC handler for querying available Snowflake accounts, if any, from the
// homepage.
void handleListAccounts(const std::string& username,
                        const core::http::Request& request,
                        core::http::Response* pResponse,
                        boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());


// RPC handler for querying available Snowflake roles, if any, from the
// homepage.
void handleListRoles(const std::string& username,
                        const core::http::Request& request,
                        core::http::Response* pResponse,
                        boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());
                        
// RPC handler for refreshing Snowflake roles, if any, from the
// homepage.
void handleRefreshRoles(const std::string& username,
                        const core::http::Request& request,
                        core::http::Response* pResponse,
                        boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Error initialize();
bool reloadConfiguration();
const SnowflakeApiClient& snowflakeApiClient();

} // namespace snowflake
} // namespace server
} // namespace rstudio

#endif // SERVER_SNOWFLAKE_AUTH_HPP
