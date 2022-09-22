/*
 * ServerSessionProxyOverlay.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef SERVER_SESSION_PROXY_OVERLAY_HPP
#define SERVER_SESSION_PROXY_OVERLAY_HPP

#include <string>
#include "../../../job_launcher/LauncherClient.hpp"

namespace rstudio {
namespace server {
namespace session_proxy {
namespace overlay {

void cacheSessionSslCert(const std::string& sessionId,
                         const std::string& username,
                         const std::string& sessionSslCert);

std::string cacheJobSessionSslCert(const rstudio::job_launcher::impls::JobPtr pJob,
                                   const std::string sessionIdentifier,
                                   const std::string username,
                                   const core::http::ErrorHandler& errorHandler);

bool getCachedSessionSslCert(const std::string& sessionId,
                             const std::string& username,
                             std::string* pOutSessionSslCert);

void removeCachedSessionSslCert(const std::string& sessionId,
                                const std::string& username);

void removeCachedSessionProxyPort(const std::string& sessionId,
                                 const std::string& username);

core::Error getLauncherSessionEndpoints(
                const std::string& sessionId,
                const std::string& username,
                const core::r_util::SessionScope& scope,
                const rstudio::job_launcher::client::GetSessionEndpointsCompletionHandler& onSessionEndpoints,
                const core::http::ErrorHandler& onSessionEndpointsError);

} // namespace overlay
} // namespace session_proxy
} // namespace server
} // namespace rstudio

#endif // SERVER_SESSION_PROXY_OVERLAY_HPP

