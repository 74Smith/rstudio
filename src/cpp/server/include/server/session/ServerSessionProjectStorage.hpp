/*
 * ServerSessionProjectStorage.hpp
 *
 * Copyright (C) 2026 by Posit Software, PBC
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

#ifndef SERVER_SESSION_PROJECT_STORAGE_HPP
#define SERVER_SESSION_PROJECT_STORAGE_HPP

#include <core/Result.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <boost/shared_ptr.hpp>

// Forward declarations
namespace server {
namespace storage {
   struct ProjectMetadata;
}
}


// Project RPC endpoint
constexpr const char * kSessionProjectStorageRpc = "/storage/project_metadata";

// Fields in the Project RPC bodies
constexpr const char * kSessionProjectStorageFieldsField = "fields";
constexpr const char * kSessionProjectStorageUsernameField = "username";
constexpr const char * kSessionProjectStorageProjectIdField = "project_id";
constexpr const char * kSessionProjectStoragePathField = "path";
constexpr const char * kSessionProjectStorageNameField = "name";
constexpr const char * kSessionProjectStorageDisplayNameField = "displayName";
constexpr const char * kSessionProjectStorageEditorField = "editor";
constexpr const char * kSessionProjectStorageEditorsField = "editors";
constexpr const char * kSessionProjectStorageLaunchParametersField = "launch_parameters";
constexpr const char * kSessionProjectStorageRVersionField = "r_version";
constexpr const char * kSessionProjectStoragePythonVersionField = "python_version";
constexpr const char * kSessionProjectStorageShareUsersField = "share_users";
constexpr const char * kSessionProjectStorageLastSessionIdField = "last_session_id";
constexpr const char * kSessionProjectStorageIsClosedField = "is_closed";
constexpr const char * kSessionProjectStorageLastUsedField = "last_used";

namespace rstudio::server::session::project_storage {

core::Error initialize();

core::Result<std::string> findUnusedProjectIdForUser(const std::string& proposedProjectId,
                                                     const std::string& username);


core::Result<bool> userHasAccessToProjectId(const std::string& projectId,
                                            const std::string& username);

void handleProjectMetadataRpc(const std::string& username,
                              const core::http::Request& request,
                              core::http::Response* pResponse);
}

#endif // SERVER_SESSION_PROJECT_STORAGE_HPP
