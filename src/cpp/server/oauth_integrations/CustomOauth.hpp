/*
 * CustomOauth.hpp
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

#ifndef CUSTOM_OAUTH_HPP
#define CUSTOM_OAUTH_HPP

#include <core/Database.hpp>
#include <core/http/URL.hpp>
#include <core/json/JsonRpc.hpp>
#include <shared_core/json/Json.hpp>

#include "../admin_ui/AdminUi.hpp"

using namespace rstudio::core;
using namespace rstudio::server::admin_ui::config::workbench::oauth_integrations;

namespace rstudio::server::oauth_integrations {
/*
 * Helper function to calculate issuer URL from auth and token endpoints
 * by finding their common base path
 */
std::string calculateIssuerFromEndpoints(const std::string& authUrl, const std::string& tokenUrl);

/*
 * Convert a CustomOauth configuration to a JSON object suitable for
 * the oauth_integrations RPC endpoint.
 */
json::Object customOauthToJson(const std::string& username,
                               const CustomOauth& customOauth,
                               boost::shared_ptr<database::IConnection> connection =
                                   boost::shared_ptr<core::database::IConnection>());

/*
 * Set the current Custom OAuth integrations from the provided configuration.
 * This will register the OAuth clients with the token store.
 */
void setCustomOAuthIntegrations(const std::vector<custom_oauth::Section>& sections,
                                boost::shared_ptr<database::IConnection> connection =
                                    boost::shared_ptr<core::database::IConnection>());

} // namespace rstudio::server::oauth_integrations

#endif // CUSTOM_OAUTH_HPP
