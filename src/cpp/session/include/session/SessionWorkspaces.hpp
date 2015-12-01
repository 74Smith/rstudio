/*
 * SessionWorkspaces.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#ifndef SESSION_WORKSPACES_HPP
#define SESSION_WORKSPACES_HPP

#include <core/r_util/RSessionContext.hpp>

#include <session/SessionLocalStreams.hpp>

// This header is basically for code and constant sharing between the
// rserver and rworkspaces processes (since both have the session/include
// directory on their include path)

#define kWorkspaces                         "workspaces"
#define kWorkspacesPath                     "/" kWorkspaces
#define kWorkspacesHome                     kWorkspacesPath "/"
#define kWorkspacesHomeApi                  kWorkspacesPath "/api"
#define kWorkspacesRpc                      "/rpc"
#define kWorkspacesDefaultSessionScope      "/default_session_scope"

namespace rstudio {
namespace session {
namespace workspaces {

inline core::r_util::SessionScope workspacesSessionScope()
{
   return core::r_util::SessionScope::fromProjectId(
            core::r_util::ProjectId(kWorkspacesId), kWorkspacesId);
}

inline core::r_util::SessionContext workspacesSessionContext(
                                             const std::string& username)
{
   return core::r_util::SessionContext(username, workspacesSessionScope());
}

inline core::FilePath workspacesLocalStreamPath(const std::string& username)
{
   std::string streamFile = core::r_util::sessionContextFile(
                                          workspacesSessionContext(username));
   return local_streams::streamPath(streamFile);
}

}  // namespace workspaces
}  // namespace session
}  // namespace rstudio

#endif // SESSION_WORKSPACES_HPP

