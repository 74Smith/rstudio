/*
 * WorkspacesApi.hpp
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

#ifndef SESSION_WORKSPACES_API_HPP
#define SESSION_WORKSPACES_API_HPP

#include <string>
#include <vector>

#include <boost/function.hpp>

#include <core/http/AsyncConnection.hpp>
#include <core/system/FileChangeEvent.hpp>
#include <shared_core/json/Json.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/BoostSignals.hpp>
#include <server_core/sessions/SessionEvents.hpp>

namespace rstudio {
namespace session {
namespace workspaces {
namespace api {

struct SessionEvents : boost::noncopyable
{
   RSTUDIO_BOOST_SIGNAL<void()> onSessionChanged;
};

SessionEvents& sessionEvents();

typedef boost::function<void(const std::vector<std::string>&,
                             const core::r_util::SessionScope&,
                             core::json::Object&)> ModifySessionFunc;

core::json::Object getConfig();

core::json::Array getActiveSessions(const std::string& hostPageUrl);

core::json::Array getActiveLauncherSessions(const std::string& hostPageUrl, const core::json::Array &jobs);

core::Error createNewSession(const std::string& hostPageUrl,
                             const std::string& projectId,
                             const std::string& workingDir,
                             const core::json::Value& launchParams,
                             const std::string& workbench,
                             const std::string& path,
                             const std::string& name,
                             const std::string& workspace,
                             std::string* pNewSessionUrl,
                             std::string* pNewSessionId,
                             std::string* pNewProjectId);

core::Error updateSessionLaunchParams(const std::string& sessionId,
                                      const core::json::Value& launchParams, std::string* pSessionUrl, std::string* pProjectId);

enum SessionOperationType
{
   Shutdown,
   Kill,
   Suspend
};

core::Error performOperationOnSessions(const std::vector<std::string>& sessionIds,
                                       SessionOperationType opType,
                                       const std::string& username,
                                       boost::shared_ptr<core::http::AsyncConnection> connection);

core::Error getRecentProjects(core::json::Array* pRecentProjects);

core::Error getSharedProjects(core::json::Array* pSharedProjects);

core::Error getSharedProjects(int maxRecords,
                              core::json::Array* pSharedProjects);

core::Error getRecentlyPublished(int maxRecords,
                                 core::json::Array* pRecentlyPublished);

core::Error addPwbRecentProjects(core::json::Array* pRecentProjects);

enum ChangeType
{
   ChangeTypeSessions,
   ChangeTypeSessionStatus,
   ChangeTypeRecentProjects,
   ChangeTypeUserSettings,
   ChangeTypeSharedProjects,
   ChangeTypeRecentlyPublished
};

std::ostream& operator<<(std::ostream& os, const ChangeType& type);

void monitorChanges(
    boost::function<void(const std::vector<ChangeType>&)> onChanges);

core::FilePath copyFirstProjectTemplate();

void updateSessionForStatusChange(server_core::sessions::SessionStatusEvent& statusEvent);

void applySessionStatusUpdate(server_core::sessions::SessionStatusUpdate& statusUpdate);

void clearInvalidSessions();

} // namespace api
} // namespace workspaces
} // namespace session
} // namespace rstudio

#endif // SESSION_WORKSPACES_API_HPP

