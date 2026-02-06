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
#include <core/r_util/RSessionContext.hpp>

namespace rstudio {
namespace server {
namespace session_proxy {
namespace overlay {

struct SessionJobInfo {
   rstudio::job_launcher::client::SessionEndpoints endpoints;
   std::string jobId;
   std::string sessionSslCert;
   std::string editor;
   boost::posix_time::ptime cacheTime;
   boost::posix_time::ptime submissionTime;
};

typedef boost::function<void(const SessionJobInfo&,bool)> SessionJobInfoHandler;

std::string getJobSessionSslCert(const rstudio::job_launcher::impls::JobPtr pJob,
                                 const std::string sessionIdentifier,
                                 const std::string username);

void cacheSessionJobInfo(const std::string& sessionId,
                         const std::string& username,
                         SessionJobInfo& jobInfo);

bool getCachedSessionJobInfo(const std::string& sessionId,
                             const std::string& username,
                             SessionJobInfo* pJobInfo);

void removeCachedSessionJobInfo(const std::string& sessionId,
                                const std::string& username);

void removeCachedSessionProxyPort(const std::string& sessionId,
                                 const std::string& username);

void getLauncherSessionJobInfo(
                const std::string& sessionId,
                const std::string& username,
                const SessionJobInfoHandler& onSessionJobInfo,
                const core::http::ErrorHandler& onSessionJobInfoError,
                const std::string& reason);

core::Error getLauncherSessionEndpoints(
                const std::string& sessionId,
                const std::string& username,
                const rstudio::job_launcher::client::GetSessionEndpointsCompletionHandler& onSessionEndpoints,
                const core::http::ErrorHandler& onSessionEndpointsError);

std::string convertToShortSessionId(const std::string& sessionId);

std::string getSessionCacheKey(const std::string& longOrShortSessionId, const std::string& username);

void sendStopSessions(const core::http::Request& request, const std::string& username,
                      const std::vector<std::string>& sessionsToShutdown, bool killSession, bool useAbort);

void sendSuspendSessions(const core::http::Request& request, const std::string& username,
                         const std::vector<std::string>& sessionsToSuspend);

core::Error allocateNewSessionUrl(const std::string& username, const std::string& workbench, const std::string& projectId,
                                  const std::string& workingDir, const core::json::Object& launchParams, const std::string& label, const std::string& hostPageUrl,
                                  std::string* pNewSessionId, std::string* pNewProjectId, std::string* pNewSessionUrl);

core::Error beginSessionResume(const std::string& username, const std::string& sessionId, const std::string& hostPageUrl,
                               const core::json::Object& launchParams, std::string* pProjectId, std::string* pSessionUrl);

} // namespace overlay
} // namespace session_proxy
} // namespace server
} // namespace rstudio

#endif // SERVER_SESSION_PROXY_OVERLAY_HPP

