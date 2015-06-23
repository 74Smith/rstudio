/*
 * SessionProcessConfigFilter.hpp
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

#ifndef SESSION_PROCESS_CONFIG_FILTER_HPP
#define SESSION_PROCESS_CONFIG_FILTER_HPP

#include <vector>

#include <boost/bind.hpp>
#include <boost/foreach.hpp>

#include <core/system/PosixSystem.hpp>
#include <core/system/PosixUser.hpp>

#include <core/r_util/REnvironment.hpp>
#include <core/r_util/RUserData.hpp>
#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RActiveSessions.hpp>

#include <session/SessionConstants.hpp>

#include <session/projects/ProjectsSettings.hpp>

// This header is basically for code and constant sharing between the
// rserver and rlauncher processes (since both have the session/include
// directory on their include path)

namespace rstudio {
namespace session {

namespace {

namespace {

inline void matchAndRestoreVersion(
      const std::string& rVersion,
      const std::string& rHomeDir,
      const std::vector<core::r_util::RVersion>& versions,
      core::system::ProcessConfig* pConfig)
{
   using namespace core::r_util;
   if (!rVersion.empty() && !rHomeDir.empty())
   {
      // find the best matching R version
      RVersion version = selectVersion(rVersion, rHomeDir, versions);
      if (!version.empty())
      {
         // set all environment variables
         BOOST_FOREACH(EnvironmentVars::value_type var,
                       version.environment())
         {
            core::system::setenv(&(pConfig->environment),
                                 var.first,
                                 var.second);
         }
      }
   }
}


} // anonymous namespace

inline void rVersionsProcessConfigFilter(
                  const core::system::user::User& user,
                  const std::vector<core::r_util::RVersion>& versions,
                  core::system::ProcessConfig* pConfig)
{
   using namespace rstudio::core;
   using namespace rstudio::core::r_util;

   // check for a session id
   std::string sessionId = core::system::getenv(pConfig->environment,
                                                kRStudioSessionScopeId);
   if (!sessionId.empty())
   {
      // remove the environment variable
      core::system::unsetenv(&(pConfig->environment), kRStudioSessionScopeId);

      // determine the user home and scratch paths
      FilePath userHomePath(user.homeDirectory);
      UserDirectories userDirs = userDirectories(SessionTypeServer,
                                                 userHomePath.absolutePath());
      core::FilePath userScratchPath(userDirs.scratchPath);

      // lookup the session and restore the R version
      ActiveSessions sessions(userScratchPath);
      boost::shared_ptr<ActiveSession> pSession = sessions.get(sessionId);
      if (!pSession->empty() && pSession->validate(userHomePath))
      {
         matchAndRestoreVersion(pSession->rVersion(),
                                pSession->rVersionHome(),
                                versions,
                                pConfig);
      }
   }
}

} // anonymous namespace



inline core::system::ProcessConfigFilter processConfigFilter(
                  const std::vector<core::r_util::RVersion>& versions)
{
   return boost::bind(rVersionsProcessConfigFilter, _1, versions, _2);
}


}  // namespace session
}  // namespace rstudio

#endif // SESSION_PROCESS_CONFIG_FILTER_HPP

