/*
 * SessionProcessConfigFilter.hpp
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

#ifndef SESSION_PROCESS_CONFIG_FILTER_HPP
#define SESSION_PROCESS_CONFIG_FILTER_HPP

#include <functional>
#include <memory>
#include <vector>

#include <boost/bind/bind.hpp>
#include <boost/foreach.hpp>

#include <shared_core/FilePath.hpp>
#include <shared_core/system/User.hpp>

#include <core/system/PosixSystem.hpp>
#include <core/system/PosixUser.hpp>
#include <core/system/Xdg.hpp>

#include <core/r_util/REnvironment.hpp>
#include <core/r_util/RUserData.hpp>
#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/r_util/RActiveSessionsStorage.hpp>

#include <session/SessionActiveSessionsStorage.hpp>
#include <session/SessionConstants.hpp>
#include <session/SessionOptions.hpp>
#include <session/RVersionSettings.hpp>

#include <session/projects/ProjectsSettings.hpp>

// This header is basically for code and constant sharing between the
// rserver and rlauncher processes (since both have the session/include
// directory on their include path)

using namespace boost::placeholders;

namespace rstudio {
namespace session {

typedef std::function<std::shared_ptr<core::r_util::IActiveSessionsStorage>(const core::system::User&, const core::FilePath&)> GetStorageFunc;

namespace {

namespace {

inline void matchAndRestoreVersion(
      const std::string& rVersion,
      const std::string& rHomeDir,
      const std::string& label,
      const std::vector<core::r_util::RVersion>& versions,
      core::system::ProcessConfig* pConfig)
{
   LOG_INFO_MESSAGE("Matching and restoring R version " + rVersion + " " +
                    rHomeDir + " " +
                    label);

   using namespace core::r_util;
   if (!rVersion.empty())
   {
      // find the best matching R version
      RVersion version = selectVersion(rVersion, rHomeDir, label, versions);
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

         LOG_INFO_MESSAGE("Selected R version " + version.number() + " " +
                          version.homeDir().getAbsolutePath() + " " +
                          label);
      }
   }
   else
   {
      LOG_WARNING_MESSAGE("R version was empty");
   }
}

inline core::r_util::SessionScope collectSessionScopeFromEnvironment(
                                      core::system::Options* pEnvironment)
{
   using namespace rstudio::core::system;
   using namespace rstudio::core::r_util;

   std::string projectId = core::system::getenv(*pEnvironment,
                                                kRStudioSessionScopeProject);
   if (!projectId.empty())
      unsetenv(pEnvironment, kRStudioSessionScopeProject);
   std::string scopeId = core::system::getenv(*pEnvironment,
                                              kRStudioSessionScopeId);
   if (!scopeId.empty())
      unsetenv(pEnvironment, kRStudioSessionScopeId);

   if (!projectId.empty() && !scopeId.empty())
      return SessionScope::fromProjectId(projectId, scopeId);
   else
      return SessionScope();
}

inline std::string getProjectFile(const core::FilePath& userHomePath,
                                  const core::FilePath& userScratchPath)
{
   using namespace core;

   // note: this mirrors the logic in SessionProjects::startup
   std::string projectFile;

   projects::ProjectsSettings projSettings(userScratchPath);
   std::string nextSessionProject = projSettings.nextSessionProject();
   std::string switchToProject = projSettings.switchToProjectPath();
   FilePath lastProjectPath = projSettings.lastProjectPath();

   if (!nextSessionProject.empty())
   {
      if (nextSessionProject != kProjectNone)
         projectFile = nextSessionProject;
   }
   else if (!switchToProject.empty())
   {
      if (switchToProject != kProjectNone)
         projectFile = switchToProject;
   }
   else if (!lastProjectPath.isEmpty())
   {
      projectFile = FilePath::createAliasedPath(lastProjectPath,
                                                userHomePath);
   }

   // ensure the path is aliased
   if (!projectFile.empty())
   {
      FilePath projectFilePath = FilePath::resolveAliasedPath(
                                                 projectFile,
                                                 userHomePath);
      projectFile = FilePath::createAliasedPath(projectFilePath,
                                                 userHomePath);
   }

   return projectFile;
}

inline void restoreRVersion(const std::string& projectFile,
                            const core::FilePath& userHomePath,
                            RVersionSettings& verSettings,
                            const std::vector<core::r_util::RVersion>& versions,
                            core::system::ProcessConfig* pConfig)
{
   using namespace core;

   FilePath projectFilePath = FilePath::resolveAliasedPath(projectFile,
                                                           userHomePath);
   FilePath projectDirPath = projectFilePath.getParent();
   std::string projectDir = FilePath::createAliasedPath(projectDirPath,
                                                        userHomePath);

   FilePath sharedProjectScratchPath = projectDirPath.completePath(".Rproj.user").completePath("shared");
   std::string rVersion, rHomeDir, label;
   verSettings.readProjectLastRVersion(projectDir, sharedProjectScratchPath, &rVersion, &rHomeDir, &label);
   if (!rVersion.empty())
   {
      matchAndRestoreVersion(rVersion, rHomeDir, label, versions, pConfig);
      return;
   }
}

} // anonymous namespace

inline void rVersionsProcessConfigFilter(
                  GetStorageFunc getStorage,
                  const core::system::User& user,
                  const std::vector<core::r_util::RVersion>& versions,
                  bool projectSharingEnabled,
                  const std::string& sharedStoragePath,
                  core::system::ProcessConfig* pConfig)
{
   using namespace rstudio::core;
   using namespace rstudio::core::system;
   using namespace rstudio::core::r_util;

   // determine the user home and scratch paths
   FilePath userHomePath(user.getHomePath());
   core::FilePath userScratchPath = core::system::xdg::userDataDir(
               user.getUsername(), userHomePath);

   LOG_INFO_MESSAGE("User dirs: " + userHomePath.getAbsolutePath() + " " +
                    userScratchPath.getAbsolutePath());

   // get the session scope if we have one
   SessionScope scope = collectSessionScopeFromEnvironment(
                                                &(pConfig->environment));

   // Don't need the R version for workspaces and if we try it creates an invalid sessions/active directory
   if (scope.isWorkspaces())
      return;

   // get access to version settings
   RVersionSettings verSettings(userScratchPath, FilePath(sharedStoragePath));

   std::shared_ptr<r_util::IActiveSessionsStorage> storage = getStorage(user, userScratchPath);

   // if we are restoring project R versions then try to do that
   if (verSettings.restoreProjectRVersion())
   {
      // find the project file, first try the scope
      std::string projectFile;
      std::string errorMsg;
      if (!scope.empty())
      {
         core::r_util::SessionScopeState state = validateSessionScope(
            storage,
            scope,
            userHomePath,
            userScratchPath,
            session::projectIdToFilePath(
               userScratchPath,
               FilePath(sharedStoragePath)),
            projectSharingEnabled,
            &projectFile,
            &errorMsg);
         // Since this is likely running after fork, before exec the logging system is not enabled but this
         // important so we send it to syslog
         if (state != core::r_util::ScopeValid)
            core::system::safeLogToSyslog("rsession", log::LogLevel::ERR, errorMsg);
      }

      // otherwise we are running in single-session mode so check
      // the projSettings
      else
      {
         projectFile = getProjectFile(userHomePath, userScratchPath);
      }

      // did we get a project file path? if so then see if we can
      // restore it's saved R version
      if (!projectFile.empty())
      {
         restoreRVersion(projectFile, userHomePath, verSettings, versions, pConfig);
         return;
      }
   }   

   // if we are running in single-session mode and without a project
   // check the single session active session entry
   if (scope.empty())
   {
      std::vector<boost::shared_ptr<r_util::ActiveSession> > sessions =
            ActiveSessions(storage, userScratchPath).list(true);
      if (sessions.size() == 1)
      {
         std::string rVersion = sessions.front()->rVersion();
         std::string rHome = sessions.front()->rVersionHome();
         std::string rVersionLabel = sessions.front()->rVersionLabel();
         matchAndRestoreVersion(rVersion, rHome, rVersionLabel, versions, pConfig);
         return;
      }
   }

   // if we to this far we weren't able to restore via a saved project
   // version. now we try to restore the R version of the session scope
   if (!scope.id().empty())
   {
      ActiveSessions sessions(storage, userScratchPath);
      boost::shared_ptr<ActiveSession> pSession = sessions.get(scope.id());
      if (!pSession->empty() && pSession->validate())
      {
         std::string rVersion = pSession->rVersion();
         std::string rVersionHome = pSession->rVersionHome();
         std::string rVersionLabel = pSession->rVersionLabel();
         if (!rVersion.empty() && !rVersionHome.empty())
         {
            matchAndRestoreVersion(rVersion,
                                   rVersionHome,
                                   rVersionLabel,
                                   versions,
                                   pConfig);
            return;
         }
      }
   }

   // didn't get a version based on the project or session so we are
   // binding to a new session/version. see if the user has a preference
   // established and if so respect it
   std::string defaultRVersion = verSettings.defaultRVersion();
   std::string defaultRVersionHome = verSettings.defaultRVersionHome();
   std::string defaultRVersionLabel = verSettings.defaultRVersionLabel();
   if (!defaultRVersion.empty() && !defaultRVersionHome.empty())
   {
      matchAndRestoreVersion(defaultRVersion,
                             defaultRVersionHome,
                             defaultRVersionLabel,
                             versions,
                             pConfig);
   }
}

} // anonymous namespace


inline core::system::ProcessConfigFilter processConfigFilter(
   GetStorageFunc getStorage,
   const std::vector<core::r_util::RVersion>& versions,
   bool projectSharingEnabled,
   const std::string& sharedStoragePath)
{
   return boost::bind(rVersionsProcessConfigFilter, getStorage, _1, versions,
                      projectSharingEnabled, sharedStoragePath, _2);
}


}  // namespace session
}  // namespace rstudio

#endif // SESSION_PROCESS_CONFIG_FILTER_HPP

