/*
 * OAuthRedirectHandler.hpp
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

#ifndef OAUTH_REDIRECT_HANDLER_HPP
#define OAUTH_REDIRECT_HANDLER_HPP

#include <core/Database.hpp>
#include <core/http/AsyncConnection.hpp>

namespace rstudio {
namespace server {
namespace openid_auth {

core::Error registerOAuthCode(const std::string& state,
                              const std::string& code,
                              boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Error getOAuthCode(const std::string& state,
                         std::string *pCode,
                         bool *pExists,
                         boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

// HTTP handler for capturing authorization codes from an OAuth2 authorizaton
// code flow. This serves user-visible "you can close this now" HTML pages.
void handleOAuthRedirect(const core::http::Request& request,
                         core::http::Response *pResponse,
                         boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

// HTTP handler for looking up authorization codes for a corresponding state
// parameter. Note that we don't use an RPC endpoint for this because we (a)
// don't need cookie-based authentication; and (b) want to make it easy to call
// from R packages.
void handleGetOAuthAuthCode(const core::http::Request& request,
                            core::http::Response *pResponse,
                            boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

} // namespace openid_auth
} // namespace server
} // namespace rstudio

#endif // OAUTH_REDIRECT_HANDLER_HPP
