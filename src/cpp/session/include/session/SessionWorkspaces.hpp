/*
 * SessionWorkspaces.hpp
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

#ifndef SESSION_WORKSPACES_HPP
#define SESSION_WORKSPACES_HPP

#include <boost/foreach.hpp>

#include <core/system/PosixUser.hpp>
#include <core/system/FileScanner.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/Xdg.hpp>

#include <shared_core/json/Json.hpp>

#include <core/r_util/RActiveSessions.hpp>
#include <core/r_util/RSessionContext.hpp>
#include <core/r_util/RActiveSessionsStorage.hpp>

#include <session/SessionConstants.hpp>
#include <session/SessionLocalStreams.hpp>
#include <session/SessionScopes.hpp>
#include <session/prefs/UserPrefs.hpp>
#include <session/prefs/UserState.hpp>

// This header is basically for code and constant sharing between the
// rserver and rworkspaces processes (since both have the session/include
// directory on their include path)

#define kWorkspaces                         "workspaces"
#define kWorkspacesPath                     "/" kWorkspaces
#define kWorkspacesHome                     kWorkspacesPath "/"
#define kWorkspacesHomePage                 "/home"
#define kWorkspacesHomeModel                kWorkspacesPath "/model"
#define kWorkspacesHomeNewSession           kWorkspacesPath "/new_session"
#define kWorkspacesHomeNewSessionUrl        kWorkspacesPath "/new_session_url"
#define kWorkspacesHomeDeleteSessionDir     kWorkspacesPath "/delete_session_dir"
#define kWorkspacesHomeSetSessionLabel      kWorkspacesPath "/set_session_label"
#define kWorkspacesHomeWriteNotebookPath    kWorkspacesPath "/write_notebook_path"
#define kWorkspacesHomeShutdownSessions     kWorkspacesPath "/shutdown_sessions"
#define kWorkspacesHomeKillSessions         kWorkspacesPath "/kill_sessions"
#define kWorkspacesHomeSuspendSessions      kWorkspacesPath "/suspend_sessions"
#define kWorkspacesHomeUpdateLaunchParams   kWorkspacesPath "/update_session_launch_params"
#define kWorkspacesHomeDownloadSession      kWorkspacesPath "/download_session"
#define kWorkspacesHomeCloseProject         kWorkspacesPath "/close_project"

#define kWorkspacesSessionStatusEventMethod "session_status_event"
#define kWorkspacesSessionStatusUpdateMethod "session_status_update"
#define kWorkspacesGetSessionInfoMethod "get_session_info"

#define kWorkspacesRpc                      "/rpc"
#define kWorkspacesDefaultSessionScope      "/default_session_scope"

namespace rstudio {
namespace session {
namespace workspaces {

namespace {

inline bool writeTimeDescending(const core::FileInfo &first,
                                const core::FileInfo& second)
{
   return first.lastWriteTime() > second.lastWriteTime();
}

inline core::Error mergeSettings(const core::FilePath& path, core::json::Object* pSettings)
{
   std::string contents;
   core::json::Value values;

   if (!path.exists())
   {
      // No work to do
      return core::Success();
   }

   // Read the settings JSON
   core::Error error = core::readStringFromFile(path, &contents);
   if (error)
      return error;

   if (contents.empty())
   {
      // No point parsing an empty file.
      return core::Success();
   }

   error = values.parse(contents);
   if (error)
      return core::Error(error.getName(), error.getCode(), "Failed to parse settings.", error, ERROR_LOCATION);

   // Extract and merge with settings given
   if (values.isObject())
   {
      *pSettings = core::json::Object::mergeObjects(*pSettings, values.getObject());
   }
   else
   {
      error = core::Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);
      error.addProperty("description", "Unexpected JSON type in file (expected object)");
      error.addProperty("path", path.getAbsolutePath());
      return error;
   }

   return core::Success();
}

inline bool initializeUserSettings(core::json::Object* pSettings)
{
   core::FilePath defaultFile, exePath;
   core::json::Object settings;
   std::string contents;

   // Get default values from the preferences schema
   core::Error error = core::system::executablePath("rworkspaces", &exePath);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }
   error = core::readStringFromFile(
         exePath.getParent().getParent().completePath("resources").completePath("schema")
                .completePath(kUserPrefsSchemaFile), &contents);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }
   error = core::json::Object::getSchemaDefaults(contents, settings);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   error = mergeSettings(core::system::xdg::systemConfigFile(kUserPrefsFile), &settings);
   if (error)
   {
      // This error isn't fatal; in the absence of valid system settings we can always use
      // previously acquired defaults
      LOG_ERROR(error);
   }

   // Get user values if they exist
   error = mergeSettings(core::system::xdg::userConfigDir().completePath(kUserPrefsFile), &settings);
   if (error)
   {
      // Just like system defaults, this error isn't fatal; in the absence of valid user settings
      // we can always use previously acquired defaults
      LOG_ERROR(error);
   }

   *pSettings = settings;
   return true;
}

struct RecentProject
{
   std::string path; // path to the project file
   std::string displayName; // optional user-supplied displayname
};

} // anonymous namespace

inline core::r_util::SessionScope workspacesSessionScope()
{
   return core::r_util::SessionScope::fromProjectId(
            core::r_util::ProjectId(kWorkspacesId, 60001), kWorkspacesId);
}

inline std::string workspacesHomeUrlPath()
{
   core::r_util::SessionScope scope = session::workspaces::workspacesSessionScope();
   std::string path = core::r_util::urlPathForSessionScope(scope);
   path += (kWorkspaces "/");
   return path;
}

inline std::string getShowServerHome()
{
   core::json::Object settings;
   if (!initializeUserSettings(&settings))
      return kServerHomeSessions;

   return settings[kShowUserHomePage].getString();
}

inline bool getReuseSessionsForProjectLinks()
{
   core::json::Object settings;
   if (!initializeUserSettings(&settings))
      return true;

   return settings[kReuseSessionsForProjectLinks].getBool();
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

inline core::FilePath getSharedProjectsPath(const core::FilePath& sharedStoragePath)
{
   return sharedStoragePath.completeChildPath(kProjectSharedDir);
}

inline core::FilePath projectClosedPath(const core::FilePath& userScratchPath, const core::r_util::ProjectId& projectId)
{
   core::FilePath projectSettingsPath = userScratchPath.completeChildPath(kProjectsSettings);
   return projectSettingsPath.completeChildPath(projectId.id() + ".closed");
}

inline bool isProjectClosed(const core::FilePath& userScratchPath, const core::r_util::ProjectId& projectId)
{
   return projectClosedPath(userScratchPath, projectId).exists();
}

inline core::Error closeProject(const core::FilePath& userScratchPath, const core::r_util::ProjectId& projectId)
{
   // The content of the file doesn't matter, but this makes it more visible
   return core::file_utils::writeFile(projectClosedPath(userScratchPath, projectId), projectId.id());
}

inline core::json::Array getActiveSessions(
                              bool useFileStorage,
                              const core::system::User& user,
                              const core::FilePath& userScratchPath,
                              const core::FilePath& sharedStoragePath,
                              core::r_util::InvokeRpc invokeRpcFunc,
                              core::r_util::FilePathToProjectId projectIdFunc,
                              const std::string& hostPageUrl,
                              std::vector<boost::shared_ptr<core::r_util::ActiveSession>>* invalidSessions)
{
   // enumerate active sessions
   using namespace core::r_util;
   core::json::Array sessionsJson;

   // Create session storage
   std::shared_ptr<core::r_util::IActiveSessionsStorage> storage;
   if (useFileStorage)
      storage.reset(new core::r_util::FileActiveSessionsStorage(userScratchPath, projectIdFunc));
   else
      storage.reset(new core::r_util::RpcActiveSessionsStorage(user, userScratchPath, invokeRpcFunc));


   std::vector<boost::shared_ptr<ActiveSession> > sessions =
       ActiveSessions(storage, userScratchPath).list(true, invalidSessions);
   BOOST_FOREACH(boost::shared_ptr<ActiveSession> pSession, sessions)
   {
      // create a scope for this session (need for the url)
      SessionScope scope;

      bool isRSession = pSession->editor() == kWorkbenchRStudio;

      ProjectId projectId;

      if (isRSession)
      {
         projectId = session::projectToProjectId(userScratchPath,
                                                 sharedStoragePath,
                                                 pSession->project());
         scope = SessionScope::fromProjectId(projectId, pSession->id());
      }
      else
      {
         scope = SessionScope::fromSessionId(pSession->id(), pSession->editor());
      }

      // create session json
      core::json::Object sessionJson;
      sessionJson["url"] = createSessionUrl(hostPageUrl, scope);

      sessionJson["id"] = pSession->id();
      sessionJson["launch_parameters"] = pSession->launchParameters();
      sessionJson["created"] = pSession->created();
      sessionJson["activity_state"] = pSession->activityState();
      sessionJson["last_state_updated"] = pSession->lastStateUpdated();
      sessionJson["label"] = pSession->label();
      sessionJson["display_name"] = pSession->label();

      if (isRSession)
      {
         if (scope.isProjectNone())
         {
            sessionJson["project"] = core::json::Value();
            sessionJson["project_id"] = kProjectNone;
         }
         else
         {
            sessionJson["project"] = scope.project();
            sessionJson["project_id"] = projectId.id();
         }

         sessionJson["working_dir"] = pSession->workingDir();
         sessionJson["running"] = pSession->running();
         sessionJson["executing"] = pSession->executing();
         sessionJson["save_prompt_required"] = pSession->savePromptRequired();
         sessionJson["last_used"] = pSession->lastUsed();
         sessionJson["r_version"] = pSession->rVersion();
         sessionJson["r_version_label"] = pSession->rVersionLabel();
         sessionJson["r_version_home"] = pSession->rVersionHome();
         sessionJson["suspend_size"] = static_cast<boost::int64_t>(
               pSession->running() ? 0 : pSession->suspendSize());
         sessionJson["workbench"] = kWorkbenchRStudio;
      }
      else
      {
         sessionJson["workbench"] = pSession->editor();
      }

      // add to sessions
      sessionsJson.push_back(sessionJson);
   }

   return sessionsJson;
}

inline core::Error getSharedProjects(int maxRecords,
                                     const core::FilePath& userHomePath,
                                     const core::FilePath& userScratchPath,
                                     const core::FilePath& sharedStoragePath,
                                     core::json::Array* pSharedProjects)
{
   using namespace core;
   core::system::FileScannerOptions options;
   options.recursive = false;
   tree<FileInfo> sharedProjectFiles;

   // if the shared projects path doesn't exist, just return an emtpy list
   FilePath sharedProjectsPath = getSharedProjectsPath(sharedStoragePath);

   if (!sharedProjectsPath.exists())
      return Success();

   // populate file information
   Error error = core::system::scanFiles(
            core::toFileInfo(sharedProjectsPath),
            options, &sharedProjectFiles);
   if (error)
      return error;

   // extract current user information
   core::system::User currentUser;
   error = core::system::User::getCurrentUser(currentUser);
   if (error)
      return error;

   // extract all the project entry files
   json::Array result;
   std::vector<FileInfo> projectEntries;
   for (tree<FileInfo>::iterator it = sharedProjectFiles.begin();
        it != sharedProjectFiles.end(); it++)
   {
      FilePath filePath(it->absolutePath());
      if (filePath.getExtensionLowerCase() != kProjectEntryExt)
         continue;
      projectEntries.push_back(*it);
   }

   // sort them by recency
   std::sort(projectEntries.begin(), projectEntries.end(), writeTimeDescending);

   // accumulate results until we run out of files or until we hit the user-
   // defined maximum
   for (std::vector<FileInfo>::iterator it = projectEntries.begin();
        it != projectEntries.end(); it++)
   {
      // attempt to read the contents from the file--it's fully expected that
      // this will fail for many files since we cannot read project entries that
      // aren't shared with us
      std::string contents;
      error = core::readStringFromFile(FilePath(it->absolutePath()), &contents);
      if (error || contents.empty())
         continue;

      // skip files that don't parse or don't parse to JSON objects
      json::Value entryVal;
      if (entryVal.parse(contents))
         continue;
      if (!entryVal.isObject())
         continue;
      json::Object entry = entryVal.getObject();

      // ensure that the project's .Rproj entry is valid if present
      json::Object::Iterator fileIt = entry.find(kProjectEntryFile);
      if (fileIt != entry.end() &&
          (*fileIt).getValue().isString())
      {
         FilePath projFile = FilePath((*fileIt).getValue().getString());
         if (!projFile.exists())
            continue;

         // the value returned by getFileChangeTime is wrong. Oh well
         // at least we can make it into a proper millis timestamp like the others
         entry["created"] = date_time::millisecondsSinceEpoch(projFile.getFileChangeTime());
      }

      // validate that we're on the list of users the project is shared with
      // (we should already be on the list since we were able to read the file,
      // so this validation is secondary)
      json::Object::Iterator entryIt = entry.find(kProjectEntrySharedWith);
      if (entryIt == entry.end())
         continue;

      // get the last write time
      entry["shared_at"] = date_time::millisecondsSinceEpoch(it->lastWriteTime());

      // get the project id
      std::string projectDir = entry["project_dir"].getString();
      // Always use the aliased project dir so we get a consistent path to project id
      std::string aliasedProjectDir = FilePath::createAliasedPath(FilePath(projectDir), userHomePath);
      r_util::ProjectId projectId = session::projectToProjectId(
           userScratchPath, sharedStoragePath, aliasedProjectDir);

      if (isProjectClosed(userScratchPath, projectId))
      {
         continue;
      }

      entry["project_id"] = projectId.asString();
      entry["original_project_id"] = FilePath(it->absolutePath()).getStem();

      // exclude if the directory doesn't exist
      FilePath projectPath = FilePath::resolveAliasedPath(projectDir,
                                                          userHomePath);
      if (!projectPath.exists())
         continue;

      FilePath rVersionPath = projectPath.completeChildPath(".Rproj.user/shared/RVersion");
      std::string rVersion;
      Error error = core::readStringFromFile(rVersionPath, &rVersion);
      if (!error && !rVersion.empty())
         entry["last_r_version"] = rVersion;

      // extract the list of shared users
      json::Value arrVal = (*entryIt).getValue();
      if (!arrVal.isArray())
         continue;
      json::Array arr = arrVal.getArray();
      for (json::Array::Iterator arrIt = arr.begin();
           arrIt != arr.end(); arrIt++)
      {
         if (!(*arrIt).isString())
            continue;
         if ((*arrIt).getString() == currentUser.getUsername())
         {
            // we're on the list! save this entry and finish up if we hit a
            // user-specified max
            result.push_back(entry);
            if (maxRecords > 0 &&
                result.getSize() >= static_cast<unsigned>(maxRecords))
               break;
         }
      }
   }

   *pSharedProjects = result;
   return Success();
}

inline core::Error getRecentProjects(const core::FilePath& userHomePath,
                                     const core::FilePath& userScratchPath,
                                     const core::FilePath& sharedStoragePath,
                                     core::json::Array* pRecentProjects)
{
   // get path to recent projects list (return success / empty list
   // if it doesn't yet exist)
   using namespace core;
   FilePath monitoredPath = userScratchPath.completeChildPath(kMonitoredPath);
   if (!monitoredPath.exists())
      return Success();
   FilePath listsPath = monitoredPath.completeChildPath(kListsPath);
   if (!listsPath.exists())
      return Success();
   FilePath projectMruPath = listsPath.completeChildPath(kProjectNameMruList);
   if (!projectMruPath.exists())
   {
      // Starting an R session will copy the legacy kProjectMruList file to the new
      // kProjectNameMruList file. This new list supports storing optional custom project names
      // (tab separated from the project path). If the user hasn't started a session
      // since upgrading fall back on the legacy list.
      projectMruPath = listsPath.completeChildPath(kProjectMruList);
      if (!projectMruPath.exists())
      {
         return Success();
      }
   }

   // read the mru
   std::vector<std::string> rawProjectMru;
   Error error = core::readStringVectorFromFile(projectMruPath, &rawProjectMru);
   if (error)
      return error;

   // split paths and optional names
   std::vector<RecentProject> projectMru;
   BOOST_FOREACH(std::string project, rawProjectMru)
   {
      RecentProject recentProject;
      size_t tabPos = project.find(kProjectNameSepChar);
      if (tabPos == std::string::npos)
      {
         recentProject.path = project;
         recentProject.displayName = "";
      }
      else
      {
         recentProject.path = project.substr(0, tabPos);
         recentProject.displayName = project.substr(tabPos + 1);
      }
      projectMru.push_back(recentProject);
   }

   // get the context identifier (used to compute the scopedScratchPath
   // for the project)
   std::string contextIdentifier;
   core::json::Object settings;
   error = mergeSettings(core::system::xdg::userDataDir().completePath(
            kUserStateFileServer), &settings);
   if (error)
   {
      LOG_ERROR(error);
   }
   else
   {
      auto it = settings.find(kContextId);
      if (it != settings.end())
      {
         contextIdentifier = (*it).getValue().getString();
      }
   }

   typedef std::map<std::string, json::Object> ProjectMapT;
   typedef ProjectMapT::iterator ProjectMapIterT;
   typedef ProjectMapT::value_type ProjectMapValueT;
   ProjectMapT uniquePaths;

   // build return objects (lookup id for each project)
   BOOST_FOREACH(RecentProject project, projectMru)
   {
      FilePath rProjFile = FilePath::resolveAliasedPath(project.path, userHomePath);

      // the rest of everything expects a directory for a project, not the .RProj file itself
      auto projDir = rProjFile.getParent();

      project.path = FilePath::createAliasedPath(projDir, userHomePath);

      // The project file might not be in a filesystem mounted on the
      // server node, in which case we can't verify that it exists or determine
      // the canonical path. However, we don't want to totally ignore the fact
      // that we can't find the file, because it's common for project
      // parent dirs to be moved or deleted. So we set a flag indicating whether
      // the server "found" the project file that the frontend can make use of.
      const bool exists = rProjFile.exists();
      std::string canonicalAliasedPath = project.path;
      if (exists)
      {
         // Skip this project if user does not have write access to the project
         // file, because this usually means their access to a shared project
         // has been revoked.
         bool writeable = false;
         Error error = rProjFile.isWriteable(writeable);
         if (error)
         {
            LOG_ERROR(error);
         }
         if (!writeable)
         {
            continue;
         }

         // Determine the canonical (but aliased) path of the project directory.
         canonicalAliasedPath = FilePath::createAliasedPath(
            FilePath(projDir.getCanonicalPath()), userHomePath);
      }

      core::r_util::ProjectId projectId = projectToProjectId(
                                                 userScratchPath,
                                                 sharedStoragePath,
                                                 canonicalAliasedPath);

      if (isProjectClosed(userScratchPath, projectId))
      {
         continue;
      }

      json::Object projectJson;
      projectJson["name"] = projDir.getFilename();
      projectJson["path"] = project.path;
      projectJson["display_name"] = project.displayName;
      projectJson["id"] = projectId.asString();
      projectJson["canonical_path"] = canonicalAliasedPath;
      projectJson["not_found"] = !exists;
      // determine last_used time if possible
      projectJson["last_used"] = json::Value();
      projectJson["last_editor"] = "RStudio";
      json::Array editors = json::Array();
      editors.push_back("RStudio");
      projectJson["editors"] = editors;
      FilePath rVersionPath = projDir.completeChildPath(".Rproj.user/shared/RVersion");
      std::string rVersion;
      Error error = core::readStringFromFile(rVersionPath, &rVersion);
      if (!error && !rVersion.empty())
         projectJson["last_r_version"] = rVersion;

      FilePath launchParametersPath = projDir.completeChildPath(".Rproj.user/shared/launch-parameters");
      std::string launchParametersJson;
      error = core::readStringFromFile(launchParametersPath, &launchParametersJson);
      if (!error && !launchParametersJson.empty())
      {
         json::Value lpval;
         error = lpval.parse(launchParametersJson);
         if (!error && lpval.isObject())
            projectJson["launch_parameters"] = lpval.getObject();
      }

      if (!contextIdentifier.empty())
      {
         FilePath persistentStatePath = projDir.completeChildPath(".Rproj.user/" +
                                 contextIdentifier + "/persistent-state");
         if (persistentStatePath.exists())
         {
            projectJson["last_used"] = date_time::millisecondsSinceEpoch(
                                         persistentStatePath.getLastWriteTime());
         }
      }
      projectJson["created"] = date_time::millisecondsSinceEpoch(rProjFile.getFileChangeTime());

      // check to see if this canonical path was already found
      // if it was, we only want to keep one of them, and its
      // path should be marked as the canonical path for clarity
      ProjectMapIterT iter = uniquePaths.find(canonicalAliasedPath);
      if (iter != uniquePaths.end())
      {
         json::Value canonicalPathJson = iter->second["canonical_path"];
         if (canonicalPathJson.isString())
         {
            std::string canonicalPath = canonicalPathJson.getString();
            iter->second["path"] = canonicalPath;
         }
      }
      else
      {
         uniquePaths[canonicalAliasedPath] = projectJson;
      }
   }

   // copy the unique project paths into the json array
   BOOST_FOREACH(const ProjectMapValueT& value, uniquePaths)
   {
      pRecentProjects->push_back(value.second);
   }

   // return success
   return Success();
}


}  // namespace workspaces
}  // namespace session
}  // namespace rstudio

#endif // SESSION_WORKSPACES_HPP

