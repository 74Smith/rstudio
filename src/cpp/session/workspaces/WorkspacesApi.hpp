/*
 * WorkspacesApi.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SESSION_WORKSPACES_API_HPP
#define SESSION_WORKSPACES_API_HPP

#include <string>

#include <core/json/Json.hpp>

#include <core/r_util/RActiveSessions.hpp>

namespace rstudio {
namespace session {
namespace workspaces {
namespace api {

bool getReuseSessionsForProjectLinks();

core::json::Array getActiveSessions(const std::string& hostPageUrl);

core::Error createNewSession(const std::string& hostPageUrl,
                             std::string* pNewSessionUrl);

core::Error getRecentProjects(core::json::Array* pRecentProjects);

core::Error getSharedProjects(int maxRecords,
                              core::json::Array* pSharedProjects);

core::Error getRecentlyPublished(int maxRecords,
                                 core::json::Array* pRecentlyPublished);

void checkForChanges();

} // namespace api
} // namespace workspaces
} // namespace session
} // namespace rstudio

#endif // SESSION_WORKSPACES_API_HPP

