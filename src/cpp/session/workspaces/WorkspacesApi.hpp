/*
 * WorkspacesApi.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SESSION_WORKSPACES_API_HPP
#define SESSION_WORKSPACES_API_HPP

#include <string>
#include <vector>

#include <boost/function.hpp>

#include <core/http/AsyncConnection.hpp>
#include <core/system/FileChangeEvent.hpp>
#include <core/json/Json.hpp>
#include <core/r_util/RActiveSessions.hpp>

namespace rstudio {
namespace session {
namespace workspaces {
namespace api {

core::json::Object getConfig();

core::json::Array getActiveSessions(const std::string& hostPageUrl);

core::Error createNewSession(const std::string& hostPageUrl,
                             const std::string& projectId,
                             const std::string& workingDir,
                             std::string* pNewSessionUrl,
                             std::string* pNewSessionId);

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

} // namespace api
} // namespace workspaces
} // namespace session
} // namespace rstudio

#endif // SESSION_WORKSPACES_API_HPP

