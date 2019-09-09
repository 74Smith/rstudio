/*
 * SessionWorkspaces.hpp
 *
 * Copyright (C) 2009-19 by RStudio, Inc.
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

#include <core/json/Json.hpp>

#include <core/r_util/RActiveSessions.hpp>
#include <core/r_util/RSessionContext.hpp>

#include <session/SessionLocalStreams.hpp>

#include <session/SessionScopes.hpp>

#include <session/SessionConstants.hpp>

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
#define kWorkspacesHomeWriteNotebookPath    kWorkspacesPath "/write_notebook_path"
#define kWorkspacesHomeShutdownSessions     kWorkspacesPath "/shutdown_sessions"
#define kWorkspacesHomeKillSessions         kWorkspacesPath "/kill_sessions"
#define kWorkspacesHomeSuspendSessions      kWorkspacesPath "/suspend_sessions"
#define kWorkspacesHomeUpdateLaunchParams   kWorkspacesPath "/update_session_launch_params"
#define kWorkspacesHomeDownloadSession      kWorkspacesPath "/download_session"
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

inline bool initializeUserSettings(core::json::Object* pSettings)
{
   core::FilePath defaultFile, exePath;
   core::json::Object settings;
   std::string contents;

   // Get default values
   core::Error error = core::system::executablePath("rworkspaces", &exePath);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }
   error = core::readStringFromFile(
         exePath.parent().complete("resources").complete(kUserPrefsSchemaFile), &contents);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }
   error = core::json::getSchemaDefaults(contents, &settings);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   // Get system setting values if they exist
   core::FilePath systemDefaults = core::system::xdg::systemConfigDir().complete(kUserPrefsFile);
   if (systemDefaults.exists())
   {
      core::json::Value defaultValues;
      error = core::readStringFromFile(systemDefaults, &contents);
      if (error)
      {
         // This error isn't fatal; in the absence of valid system settings we can always use
         // previously acquired defaults
         LOG_ERROR(error);
      }
      else 
      {
         error = core::json::parse(contents, ERROR_LOCATION, &defaultValues);
         if (error)
         {
            LOG_ERROR(error);
         }

         // Merge system values over defaults
         if (defaultValues.type() == core::json::ObjectType)
         {
            settings = core::json::merge(settings, defaultValues.get_obj());
         }
      }
   }

   // Get user values if they exist
   core::FilePath userDefaults = core::system::xdg::userConfigDir().complete(kUserPrefsFile);
   if (userDefaults.exists())
   {
      core::json::Value defaultValues;
      error = core::readStringFromFile(userDefaults, &contents);
      if (error)
      {
         // Just like system defaults, this error isn't fatal; in the absence of valid user settings
         // we can always use previously acquired defaults
         LOG_ERROR(error);
      }
      else 
      {
         error = core::json::parse(contents, ERROR_LOCATION, &defaultValues);
         if (error)
         {
            LOG_ERROR(error);
         }

         // Merge user values over defaults
         if (defaultValues.type() == core::json::ObjectType)
         {
            settings = core::json::merge(settings, defaultValues.get_obj());
         }
      }
   }

   *pSettings = settings;
   return true;
}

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

   return settings[kShowUserHomePage].get_str();
}

inline bool getReuseSessionsForProjectLinks()
{
   core::json::Object settings;
   if (!initializeUserSettings(&settings))
      return true;

   return settings[kReuseSessionsForProjectLinks].get_bool();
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
   return sharedStoragePath.childPath(kProjectSharedDir);
}

inline core::json::Array getActiveSessions(
                              const core::FilePath& userHomePath,
                              const core::FilePath& userScratchPath,
                              const core::FilePath& sharedStoragePath,
                              bool sharedProjectsEnabled,
                              const std::string& hostPageUrl)
{
   // enumerate active sessions
   using namespace core::r_util;
   core::json::Array sessionsJson;
   std::vector<boost::shared_ptr<ActiveSession> > sessions =
       ActiveSessions(userScratchPath).list(userHomePath, sharedProjectsEnabled);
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
         sessionJson["project_id"] = kProjectNone;
         sessionJson["display_name"] = pSession->workingDir();
      }
      else
      {
         sessionJson["project"] = scope.project();
         sessionJson["project_id"] = projectId.id();
         sessionJson["display_name"] = pSession->project();
      }

      sessionJson["id"] = pSession->id();
      sessionJson["working_dir"] = pSession->workingDir();
      sessionJson["running"] = pSession->running();
      sessionJson["executing"] = pSession->executing();
      sessionJson["save_prompt_required"] = pSession->savePromptRequired();
      sessionJson["last_used"] = pSession->lastUsed();
      sessionJson["r_version"] = pSession->rVersion();
      sessionJson["r_version_label"] = pSession->rVersionLabel();
      sessionJson["r_version_home"] = pSession->rVersionHome();
      sessionJson["label"] = pSession->label();
      sessionJson["suspend_size"] = static_cast<boost::int64_t>(
            pSession->running() ? 0 : pSession->suspendSize());
      sessionJson["launch_parameters"] = pSession->launchParameters();
      sessionJson["created"] = pSession->created();
      sessionJson["workbench"] = kWorkbenchRStudio;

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
   core::system::user::User currentUser;
   error = core::system::user::currentUser(&currentUser);
   if (error)
      return error;

   // extract all the project entry files
   json::Array result;
   std::vector<FileInfo> projectEntries;
   for (tree<FileInfo>::iterator it = sharedProjectFiles.begin();
        it != sharedProjectFiles.end(); it++)
   {
      FilePath filePath(it->absolutePath());
      if (filePath.extensionLowerCase() != kProjectEntryExt)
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
      if (!json::parse(contents, &entryVal))
         continue;
      if (entryVal.type() != json::ObjectType)
         continue;
      json::Object entry = entryVal.get_obj();

      // ensure that the project's .Rproj entry is valid if present
      json::Object::iterator fileIt = entry.find(kProjectEntryFile);
      if (fileIt != entry.end() &&
          (*fileIt).value().type() == json::StringType)
      {
         if (!FilePath((*fileIt).value().get_str()).exists())
            continue;
      }

      // validate that we're on the list of users the project is shared with
      // (we should already be on the list since we were able to read the file,
      // so this validation is secondary)
      json::Object::iterator entryIt = entry.find(kProjectEntrySharedWith);
      if (entryIt == entry.end())
         continue;

      // get the last write time
      entry["shared_at"] = date_time::millisecondsSinceEpoch(it->lastWriteTime());

      // get the project id
      std::string projectDir = entry["project_dir"].get_str();
      r_util::ProjectId projectId = session::projectToProjectId(
           userScratchPath, sharedStoragePath, projectDir);
      entry["project_id"] = projectId.asString();

      // exclude if the directory doesn't exist
      FilePath projectPath = FilePath::resolveAliasedPath(projectDir,
                                                          userHomePath);
      if (!projectPath.exists())
         continue;

      // extract the list of shared users
      json::Value arrVal = (*entryIt).value();
      if (arrVal.type() != json::ArrayType)
         continue;
      json::Array arr = arrVal.get_array();
      for (json::Array::iterator arrIt = arr.begin();
           arrIt != arr.end(); arrIt++)
      {
         if ((*arrIt).type() != json::StringType)
            continue;
         if ((*arrIt).get_str() == currentUser.username)
         {
            // we're on the list! save this entry and finish up if we hit a
            // user-specified max
            result.push_back(entry);
            if (maxRecords > 0 &&
                result.size() >= static_cast<unsigned>(maxRecords))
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
   FilePath monitoredPath = userScratchPath.childPath(kMonitoredPath);
   if (!monitoredPath.exists())
      return Success();
   FilePath listsPath = monitoredPath.childPath(kListsPath);
   if (!listsPath.exists())
      return Success();
   FilePath projectMruPath = listsPath.childPath(kProjectMruList);
   if (!projectMruPath.exists())
      return Success();

   // read the mru
   std::vector<std::string> projectMru;
   Error error = core::readStringVectorFromFile(projectMruPath, &projectMru);
   if (error)
      return error;

   // get the context identifier (used to compute the scopedScratchPath
   // for the project)
   std::string contextIdentifier;
   core::FilePath stateFile = core::system::xdg::userDataDir().complete(kUserStateFile);
   if (stateFile.exists())
   {
      std::string contents;
      error = readStringFromFile(stateFile, &contents);
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         json::Value state;
         error = json::parse(contents, ERROR_LOCATION, &state);
         if (error)
         {
            LOG_ERROR(error);
         }
         else if (state.type() == json::ObjectType)
         {
            json::Object userState = state.get_obj();
            auto it = userState.find(kContextIdentifier);
            if (it != userState.end())
            {
               contextIdentifier = (*it).value().get_str();
            }
         }
      }
   }

   typedef std::map<std::string, json::Object> ProjectMapT;
   typedef ProjectMapT::iterator ProjectMapIterT;
   typedef ProjectMapT::value_type ProjectMapValueT;
   ProjectMapT uniquePaths;

   // build return objects (lookup id for each project)
   BOOST_FOREACH(std::string project, projectMru)
   {
      // convert .Rproj to directory
      FilePath projPath = FilePath::resolveAliasedPath(project, userHomePath);
      if (!projPath.isDirectory())
         projPath = projPath.parent();
      project = FilePath::createAliasedPath(projPath, userHomePath);

      // skip if directory doesn't exist
      if (!projPath.exists())
         continue;

      bool writeable = false;
      Error error = system::isFileWriteable(projPath, &writeable);

      if (error)
         LOG_ERROR(error);

      // skip if user does not have write access to the project file
      if (!writeable)
         continue;

      // get the canonical (but aliased) path of the project directory
      FilePath canonicalPath = FilePath(projPath.canonicalPath());
      std::string canonicalAliasedPath = FilePath::createAliasedPath(canonicalPath, userHomePath);

      core::r_util::ProjectId projectId = projectToProjectId(
                                                 userScratchPath,
                                                 sharedStoragePath,
                                                 project);
      json::Object projectJson;
      projectJson["name"] = projPath.filename();
      projectJson["path"] = project;
      projectJson["id"] = projectId.asString();
      projectJson["canonical_path"] = canonicalAliasedPath;
      // determine last_used time if possible
      projectJson["last_used"] = json::Value();
      if (!contextIdentifier.empty())
      {
         FilePath persistentStatePath = projPath.childPath(".Rproj.user/" +
                                 contextIdentifier + "/persistent-state");
         if (persistentStatePath.exists())
         {
            projectJson["last_used"] = date_time::millisecondsSinceEpoch(
                                         persistentStatePath.lastWriteTime());
         }
      }

      // check to see if this canonical path was already found
      // if it was, we only want to keep one of them, and its
      // path should be marked as the canonical path for clarity
      ProjectMapIterT iter = uniquePaths.find(canonicalAliasedPath);
      if (iter != uniquePaths.end())
      {
         json::Object& duplicateProjectJson = iter->second;
         duplicateProjectJson["path"] = duplicateProjectJson["canonical_path"];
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

