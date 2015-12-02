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

#include <boost/foreach.hpp>

#include <core/json/Json.hpp>

#include <core/r_util/RActiveSessions.hpp>
#include <core/r_util/RSessionContext.hpp>

#include <session/SessionLocalStreams.hpp>

#include <session/SessionScopes.hpp>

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

inline core::json::Array getActiveSessions(
                              const core::FilePath& userHomePath,
                              const core::FilePath& userScratchPath,
                              const core::FilePath& sharedStoragePath,
                              const std::string& hostPageUrl)
{
   // enumerate active sessions
   using namespace core::r_util;
   core::json::Array sessionsJson;
   std::vector<boost::shared_ptr<ActiveSession> > sessions =
                     ActiveSessions(userScratchPath).list(userHomePath);
   BOOST_FOREACH(boost::shared_ptr<ActiveSession> pSession, sessions)
   {
      // create a scope for this session (need for the url)
      ProjectId projectId = session::projectToProjectId(userScratchPath,
                                                        sharedStoragePath,
                                                        pSession->project());
      SessionScope scope = SessionScope::fromProjectId(projectId,
                                                       pSession->id());

      // create session json
      core::json::Object sessionJson;
      sessionJson["url"] = createSessionUrl(hostPageUrl, scope);

      if (scope.isProjectNone())
      {
         sessionJson["project"] = core::json::Value();
         sessionJson["display_name"] = pSession->workingDir();
      }
      else
      {
         sessionJson["project"] = scope.project();
         sessionJson["display_name"] = pSession->project();
      }

      sessionJson["working_dir"] = pSession->workingDir();
      sessionJson["running"] = pSession->running();
      sessionJson["last_used"] = pSession->lastUsed();
      sessionJson["r_version"] = pSession->rVersion();
      sessionJson["r_version_home"] = pSession->rVersionHome();

      // add to sessions
      sessionsJson.push_back(sessionJson);
   }

   return sessionsJson;
}

}  // namespace workspaces
}  // namespace session
}  // namespace rstudio

#endif // SESSION_WORKSPACES_HPP

