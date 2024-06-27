/*
 * SnowflakeApiClient.hpp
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

#ifndef SNOWFLAKE_API_CLIENT_HPP
#define SNOWFLAKE_API_CLIENT_HPP

#include <functional>

#include <core/Result.hpp>

#include <shared_core/Error.hpp>

#include "SnowflakeConfig.hpp"

namespace rstudio {
namespace server {
namespace snowflake {

using SendRequestFunction = 
   std::function<core::Error(const core::http::Request&, core::http::Response*)>;


/**
 * The user agent string used by the Snowflake API client to identify to
 * Snowflake that requests are coming from Workbench.
 * Follows the format of the SF_PARTNER variable used by sessions, but
 * omits the session type and version.
 */
static constexpr const char* kUserAgent = "posit_workbench";

class SnowflakeApiClient
{
public:
   SnowflakeApiClient(SendRequestFunction sendRequest);
   ~SnowflakeApiClient() = default;

   /**
    * Retrieves the current available roles from Snowflake for a given account.
    *
    * @param account The Snowflake account for which to retrieve the roles.
    * @param token The authentication token to use for the API request.
    * @return A Result object containing a JSON Array of the available roles on
    *         success, or an error message on failure.
    */
   core::Result<core::json::Array> getCurrentAvailableRoles(
                                       const SnowflakeAccount& account,
                                       const std::string& token) const;

private:
   core::Error submitRequest(const std::string& issuer,
                             const std::string& token,
                             const std::string& body,
                             core::http::Response* pResponse) const;
   core::Result<core::json::Array> getDataFromResponse(const core::http::Response& response) const;
   SendRequestFunction sendRequest_;
};

} // namespace snowflake
} // namespace server
} // namespace rstudio

#endif // SNOWFLAKE_API_CLIENT_HPP
