/*
 * ServerOAuthIntegrations.hpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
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

#ifndef SERVER_OAUTH_INTEGRATIONS_HPP
#define SERVER_OAUTH_INTEGRATIONS_HPP

#include <core/Database.hpp>
#include <core/Result.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <shared_core/Error.hpp>

#include "../admin_ui/AdminUi.hpp"

namespace rstudio::server::oauth_integrations {

/**
 * @brief Handles JSON-RPC requests to list OAuth integrations and their authentication status
 *
 * Returns configured OAuth providers with authentication details for the specified user.
 * Checks feature gating, validates configuration, and queries token store for auth status.
 *
 * @param username Username to check for existing OAuth authentications
 * @param configResult Admin UI configuration containing OAuth integration settings
 * @param request Incoming HTTP request for JSON-RPC processing
 * @param pResponse HTTP response object to populate with JSON-RPC response
 * @param connection Optional database connection (will use default otherwise)
 */
void handleListOAuthIntegrations(const std::string& username,
                                 const core::Result<admin_ui::Config>& configResult,
                                 const core::http::Request& request,
                                 core::http::Response* pResponse,
                                 boost::shared_ptr<core::database::IConnection> connection =
                                     boost::shared_ptr<core::database::IConnection>());

/**
 * @brief Loads and validates OAuth integrations configuration from admin UI
 *
 * Processes OAuth configuration changes, validates custom OAuth providers,
 * and registers OAuth clients with the token store. Sets configuration loaded flag.
 *
 * @param config Admin UI configuration result containing OAuth integration settings
 * @param connection Optional database connection (will use default otherwise)
 */
void handleLoadOAuthIntegrationsConfig(const core::Result<admin_ui::Config>& config,
                                       boost::shared_ptr<core::database::IConnection> connection =
                                           boost::shared_ptr<core::database::IConnection>());

core::Error initialize();

} // namespace rstudio::server::oauth_integrations

#endif // SERVER_OAUTH_INTEGRATIONS_HPP
