/*
 * WorkspacesApi.cpp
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

#include <signal.h>

#include "WorkspacesApi.hpp"

#include <core/BoostThread.hpp>
#include <shared_core/Error.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/SocketRpc.hpp>
#include <core/system/Environment.hpp>
#include <core/system/FileMonitor.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/Process.hpp>
#include <core/system/ShellUtils.hpp>
#include <core/system/Xdg.hpp>
#include <core/text/DcfParser.hpp>

#include <server_core/sessions/SessionPidToContext.hpp>
#include <server_core/launcher/LauncherConstants.hpp>

#include <session/SessionWorkspaces.hpp>

#include "WorkspacesOptions.hpp"

#define kServerTmpDirEnvVar "RS_SERVER_TMP_DIR"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace session {
namespace workspaces {
namespace api {

namespace {

// return the path of the directory containing active session storage
FilePath activeSessionsDir()
{
   return core::r_util::ActiveSessions(options().userScratchPath()).storagePath();
}

// return the directory where the recent projects MRU is stored
// (returns an empty FilePath if the directory doesn't exist)
FilePath recentProjectsDir()
{
   using namespace core;
   FilePath monitoredPath = options().userScratchPath().completeChildPath(kMonitoredPath);
   if (!monitoredPath.exists())
      return FilePath();
   FilePath listsPath = monitoredPath.completeChildPath(kListsPath);
   if (!listsPath.exists())
      return FilePath();

   return listsPath;
}

// return the directory where user settings are stored
// (returns an empty FilePath if the directory doesn't exist)
FilePath userSettingsDir()
{
   using namespace core;
   FilePath userSettingsPath = core::system::xdg::userConfigDir();
   if (!userSettingsPath.exists())
      return FilePath();

   return userSettingsPath;
}

// return the directory where shared projects are stored
// (returns an empty FilePath if the directory doesen't exist)
FilePath sharedProjectsDir()
{
   FilePath dir = workspaces::getSharedProjectsPath(options().sharedStoragePath());
   if (!dir.exists())
      return FilePath();
   else
      return dir;
}

// return the directory of the DCF file containing the publishing history
// (returns an empty FilePath if the directory doesen't exist)
FilePath recentlyPublishedDir()
{
   // first the main config dir
   FilePath configDir;
   std::string xdgConfigHome = core::system::getenv("XDG_CONFIG_HOME");
   if (!xdgConfigHome.empty())
   {
      configDir = FilePath::resolveAliasedPath(xdgConfigHome,
                                               options().userHomePath());
   }
   else
   {
      configDir = options().userHomePath().completeChildPath(".config");
   }

   // if it doesn't exist return nothing
   if (!configDir.exists())
      return FilePath();

   // find the rsconnect deployment folder
   FilePath publishedDir = configDir.completeChildPath("R/rsconnect/deployments");
   if (!publishedDir.exists())
   {
      // older versions of the rsconnect package use the 'connect' folder, so
      // check there if we didn't find the 'rsconnect' folder
      publishedDir = configDir.completeChildPath("R/connect/deployments");
   }

   // return nothing if we found no deployment folder
   if (!publishedDir.exists())
      return FilePath();

   // return the path
   return publishedDir;
}

struct SessionInfo
{
   SessionInfo()
      : pid(boost::optional<pid_t>()),
        pidStr(""),
        session()
   {
   }

   boost::optional<pid_t> pid;
   std::string pidStr;
   boost::shared_ptr<r_util::ActiveSession> session;
};

void copyVSCodeUserSettingsTemplate()
{
   // load user settings template
   FilePath templatePath = core::system::xdg::findSystemConfigFile(
         "VS Code user settings", "vscode-user-settings.json");
   if (!templatePath.exists())
      return;

   std::string templateContents;
   Error error = core::readStringFromFile(templatePath, &templateContents);
   if (error)
   {
      error.addProperty("description",
                        "Could not copy vscode-user-settings.json template settings: "
                        "could not read vscode-user-settings.json file from " + templatePath.getAbsolutePath());
      LOG_ERROR(error);
      return;
   }

   // bail if there's nothing in the file
   if (templateContents.empty())
      return;

   // parse template into json
   json::Object settingsObj;
   error = settingsObj.parse(templateContents);
   if (error)
   {
      error.addProperty("description",
                        "Could not copy vscode-user-settings.json template settings: "
                        "invalid vscode-user-settings JSON in " + templatePath.getAbsolutePath());
      LOG_ERROR(error);
      return;
   }

   // load vscode user settings if it exists - create it if not
   FilePath dataDir = options().codeServerUserDataDir();
   FilePath userDir = dataDir.completePath("User");
   error = userDir.ensureDirectory();
   if (error)
   {
      error.addProperty("description",
                        "Could not copy vscode-user-settings.json template settings: "
                        "could not create code-server user settings directory " + userDir.getAbsolutePath());
      LOG_ERROR(error);
      return;
   }

   FilePath userSettings = userDir.completePath("settings.json");
   if (!userSettings.exists())
   {
      error = core::writeStringToFile(userSettings, "{}");
      if (error)
      {
         error.addProperty("description",
                           "Could not copy vscode-user-settings.json template settings: "
                           "could not create code-server user settings file " + userSettings.getAbsolutePath());
         LOG_ERROR(error);
         return;
      }
   }

   std::string userSettingsContents;
   error = core::readStringFromFile(userSettings, &userSettingsContents);
   if (error)
   {
      error.addProperty("description",
                        "Could not copy vscode-user-settings.json template settings: "
                        "could not read user settings at " + userSettings.getAbsolutePath());
      LOG_ERROR(error);
      return;
   }

   json::Object userSettingsObj;
   error = userSettingsObj.parse(userSettingsContents);
   if (error)
   {
      error.addProperty("description",
                        "Could not copy vscode-user-settings.json template settings: "
                        "invalid code-server user settings at " + userSettings.getAbsolutePath());
      LOG_ERROR(error);
      return;
   }

   json::Object mergedSettings = json::Object::mergeObjects(settingsObj, userSettingsObj);
   std::string newSettingsContent = mergedSettings.writeFormatted();

   error = core::writeStringToFile(userSettings, newSettingsContent);
   if (error)
   {
      error.addProperty("description",
                        "Could not copy vscode-user-settings.json template settings: "
                        "could not write new user settings at " + userSettings.getAbsolutePath());
      LOG_ERROR(error);
      return;
   }
}

} // anonymous namespace


json::Object getConfig()
{
   json::Object configJson;
   configJson["reuseSessionsForProjectLinks"] =
         workspaces::getReuseSessionsForProjectLinks();
   return configJson;
}

json::Array getActiveSessions(const std::string& hostPageUrl)
{
   return session::workspaces::getActiveSessions(
            options().userHomePath(),
            options().userScratchPath(),
            options().sharedStoragePath(),
            options().allowProjectSharing(),
            hostPageUrl);
}

bool hasTag(const std::string& tagToFind, const std::string& actualTag)
{
   return actualTag.find(tagToFind) != std::string::npos;
}

void externalWorkbenchSessionsFromJobs(const json::Array& jobs,
                                       const std::string& hostPageUrl,
                                       const std::string& sessionTag,
                                       const ModifySessionFunc& modifySession,
                                       json::Array* sessions)
{
   using namespace core::r_util;

   for (const json::Value& val : jobs)
   {
      if (!val.isObject())
         continue;

      const json::Object& jobObj = val.getObject();

      json::Array tagsArray;
      Error error = json::readObject(jobObj,
                                     "tags", tagsArray);
      if (error)
      {
         LOG_ERROR(error);
         continue;
      }

      std::vector<std::string> tags;
      tagsArray.toVectorString(tags);

      bool isSession = std::find_if(tags.begin(),
                                    tags.end(),
                                    boost::bind<bool>(hasTag, sessionTag, _1)) != tags.end();
      if (!isSession)
         continue;

      // we only want to return external workbench sessions (e.g. Jupyter) if they are running,
      // since such sessions do not support suspend/resume semantics
      std::string status;
      error = json::readObject(jobObj,
                               "status", status);
      if (error)
      {
         LOG_ERROR(error);
         continue;
      }

      if (status != "Pending" && status != "Running")
         continue;

      // create a scope for this session (need for the url)
      auto iter = std::find_if(tags.begin(),
                               tags.end(),
                               boost::bind<bool>(hasTag, kSessionIdTag, _1));
      if (iter == tags.end())
      {
         LOG_ERROR_MESSAGE("Jupyter Session missing session id tag: " + val.write());
         continue;
      }

      // strip off the session  and project IDs
      std::string tag = *iter;
      std::string projectId = tag.substr(tag.size() - 16, 8);
      std::string sessionId = tag.substr(tag.size() - 8);

      ProjectId pid(projectId);
      SessionScope scope = SessionScope::fromProjectId(pid, sessionId);

      std::string workingDir, submissionTime;
      error = json::readObject(jobObj,
                               "workingDirectory", workingDir,
                               "submissionTime", submissionTime);
      if (error)
      {
         LOG_ERROR(error);
         continue;
      }

      // get session name
      iter = std::find_if(tags.begin(),
                          tags.end(),
                          boost::bind<bool>(hasTag, kLauncherRSessionNameTag, _1));
      if (iter == tags.end())
      {
         LOG_ERROR_MESSAGE("Session job missing missing name tag: " + val.write());
         continue;
      }

      std::string nameTag = *iter;
      std::string jobName = nameTag.substr(nameTag.find(":") + 1);
      std::string url = createSessionUrl(hostPageUrl, scope);

      // create session json
      core::json::Object sessionJson;
      sessionJson["url"] = url;
      sessionJson["running"] = status == "Running";
      sessionJson["id"] = sessionId;
      sessionJson["working_dir"] = workingDir;
      sessionJson["created"] = submissionTime;
      sessionJson["workbench"] = scope.workbench();
      sessionJson["display_name"] = jobName;

      if (modifySession)
         modifySession(tags, scope, sessionJson);

      // add the session to the array
      sessions->push_back(sessionJson);
   }
}

void jupyterSessionsFromJobs(const json::Array& jobs,
                             const std::string& hostPageUrl,
                             json::Array* jupyterSessions)
{
   using namespace core::r_util;

   auto overrideSessionObject = [](const std::vector<std::string>& tags,
                                   const SessionScope& sessionScope,
                                   core::json::Object& sessionJson)
   {
      // get the notebook path, if applicable
      std::string notebook;
      auto iter = std::find_if(tags.begin(),
                               tags.end(),
                               boost::bind<bool>(hasTag, kLauncherJupyterNotebookTag, _1));
      if (iter != tags.end())
      {
         notebook = (*iter).substr((*iter).find(":") + 1);
      }

      //append notebook path to URL if applicable
      if (!notebook.empty())
      {
         if (sessionScope.isJupyterNotebook())
            sessionJson["url"] = sessionJson["url"].getString() + "notebooks/" + notebook;
         else
            sessionJson["url"] = sessionJson["url"].getString() + "lab/tree/" + notebook;
      }
   };

   externalWorkbenchSessionsFromJobs(jobs,
                                     hostPageUrl,
                                     kLauncherJupyterSessionTag,
                                     overrideSessionObject,
                                     jupyterSessions);
}

Error getActiveSessionObjects(const std::string& username, std::vector<SessionInfo>& outSessions)
{
   std::vector<boost::shared_ptr<r_util::ActiveSession> > sessions =
         r_util::ActiveSessions(options().userScratchPath()).list(options().userHomePath(),
                                                                  options().allowProjectSharing());

   BOOST_FOREACH(const boost::shared_ptr<r_util::ActiveSession>& session, sessions)
   {
      SessionInfo sessionInfo;
      sessionInfo.session = session;

      // get the project id for the session
      r_util::ProjectId projectId = session::projectToProjectId(options().userScratchPath(),
                                                        options().sharedStoragePath(),
                                                        session->project());

      // get the pid for the session
      pid_t pid = server_core::sessions::findSessionPid(session->id(), username);
      if (pid > 0 )
         sessionInfo.pid = pid;
      else
         sessionInfo.pid = boost::none;

      // verify that the process exists
      // it is possible that it has gone down
      // but the pid file was not cleaned up
      if (sessionInfo.pid && !core::system::isProcessRunning(sessionInfo.pid.get()))
         sessionInfo.pid = boost::none;

      outSessions.push_back(sessionInfo);
   }

   return Success();
}

Error destroySession(const boost::shared_ptr<r_util::ActiveSession>& session)
{
   using namespace r_util;

   if (!session)
      return Success();

   // destroy user session data
   Error error = session->destroy();
   if (error)
      return error;

   // destroy system session data
   std::string rootDir = options().sharedStoragePath().getAbsolutePath();
   if (rootDir.empty())
      rootDir = core::system::getenv(kServerTmpDirEnvVar);

   FilePath activeSessionsDir = FilePath(rootDir).completeChildPath("sessions").completeChildPath(system::username());
   boost::shared_ptr<GlobalActiveSession> globalActiveSession =
         GlobalActiveSessions(activeSessionsDir).get(session->id());

   if (globalActiveSession)
   {
      error = globalActiveSession->destroy();
      if (error)
         return error;
   }

   return Success();
}

void handleSessionRpcResponse(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   const http::Response& response,
   pid_t pid,
   boost::shared_ptr<SessionInfo> sessionInfo,
   SessionOperationType opType)
{
   if (opType != Shutdown) return;

   // now that the session has been stopped, delete the session dir
   // once the process has gone down. deleting its dirs can be catastrophic
   // before the process has actually had a chance to shut down
   core::system::ProcessOptions options;
   bool success = false;
   int elapsedTries = 0;

   do
   {
      if (!core::system::isProcessRunning(pid))
      {
         success = true;
         break;
      }

      boost::this_thread::sleep(boost::posix_time::milliseconds(100));
   } while (++elapsedTries < 150);

   if (success)
   {
      if (sessionInfo)
      {
         Error error = destroySession(sessionInfo->session);
         if (error)
            LOG_ERROR(error);
      }
   }
   else
   {
      LOG_WARNING_MESSAGE(std::string("Could not clean up session directory after aborting session: process ") +
                          sessionInfo->pidStr + " still running");
   }
}

void handleLauncherSessionRpcResponse(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   const http::Response& response,
   boost::shared_ptr<SessionInfo> sessionInfo,
   SessionOperationType opType)
{
   // allow Ok and Not Found responses
   // Not Found indicates the Job does not exist
   // in this case, we'd still want to clean up the session on disk
   if (response.statusCode() != http::status::Ok &&
       response.statusCode() != http::status::NotFound)
      return;

   if (opType != Shutdown && opType != Kill)
      return;

   // session successfully stopped - clean up session dir
   if (sessionInfo)
   {
      Error error = destroySession(sessionInfo->session);
      if (error)
         LOG_ERROR(error);
   }
}

void handleSessionRpcError(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   const Error& error)
{
   // simply log the error if we couldn't abort the session
   // this will not make it back to the UI since this call
   // was fire-and-forget
   LOG_ERROR(error);
}

Error doLauncherSessionOperation(const std::string& sessionId,
                                 const SessionInfo* pInfoPtr,
                                 SessionOperationType opType,
                                 const std::string& username,
                                 boost::shared_ptr<core::http::AsyncConnection> pConnection)
{   
   if (opType == Shutdown)
   {
      json::Array params;
      params.push_back(json::Value(sessionId));
      params.push_back(json::Value(username));

      // send kill method
      boost::shared_ptr<SessionInfo> state;
      if (pInfoPtr)
         state.reset(new SessionInfo(*pInfoPtr));

      server_core::sessions::sendMethodToLocalServer(
               pConnection->ioService(),
               "job_launcher_rpc/shutdown_session",
               params,
               options().rpcSharedSecret(),
               boost::bind(handleLauncherSessionRpcResponse, pConnection, _1, state, opType),
               boost::bind(handleSessionRpcError, pConnection, _1));
   }
   else if (opType == Kill)
   {
      json::Array params;
      params.push_back(json::Value(sessionId));
      params.push_back(json::Value(username));

      // send kill method
      boost::shared_ptr<SessionInfo> state;
      if (pInfoPtr)
         state.reset(new SessionInfo(*pInfoPtr));

      server_core::sessions::sendMethodToLocalServer(
               pConnection->ioService(),
               "job_launcher_rpc/kill_session",
               params,
               options().rpcSharedSecret(),
               boost::bind(handleLauncherSessionRpcResponse, pConnection, _1, state, opType),
               boost::bind(handleSessionRpcError, pConnection, _1));
   }
   else if (opType == Suspend)
   {
      json::Array params;
      params.push_back(json::Value(true));

      // send suspend method
      boost::shared_ptr<SessionInfo> state;
      if (pInfoPtr)
         state.reset(new SessionInfo(*pInfoPtr));

      server_core::sessions::sendMethodToLauncherSession(
               pConnection->ioService(),
               sessionId,
               username,
               "suspend_session",
               params,
               options().rpcSharedSecret(),
               boost::bind(handleLauncherSessionRpcResponse, pConnection, _1, state, opType),
               boost::bind(handleSessionRpcError, pConnection, _1));
   }

   return Success();
}

Error doSessionOperation(const std::string& sessionId,
                         const SessionInfo* pInfoPtr,
                         SessionOperationType opType,
                         const std::string& username,
                         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // attempt to find the session's pid
   pid_t pid = -1;
   if (!pInfoPtr)
      pid = server_core::sessions::findSessionPid(sessionId, username);
   else if (pInfoPtr->pid)
      pid = pInfoPtr->pid.get();

   if (pid > 0)
   {
      // the session has a pid/is running, so perform the requested operation
      if (opType == Shutdown)
      {
         // no next-project param
         json::Array params;
         params.push_back(json::Value(""));

         // send abort method asynchronously
         boost::shared_ptr<SessionInfo> state;
         if (pInfoPtr)
            state.reset(new SessionInfo(*pInfoPtr));

         server_core::sessions::sendMethodToSession(
                  pConnection->ioService(),
                  username,
                  "abort",
                  params,
                  pid,
                  boost::bind(handleSessionRpcResponse, pConnection, _1, pid, state, opType),
                  boost::bind(handleSessionRpcError, pConnection, _1));
      }
      else if (opType == Kill)
      {
         // kill all of the session's child processes
         Error error = system::terminateChildProcesses(pid, SIGKILL);
         if (error)
            return error;

         // then kill the session itself
         if (::kill(pid, SIGKILL) == -1)
            return systemError(errno, ERROR_LOCATION);

         // now that the process is killed, delete its info
         if (pInfoPtr)
         {
            error = destroySession(pInfoPtr->session);
            if (error)
               return error;
         }
      }
      else if (opType == Suspend)
      {
         json::Array params;
         params.push_back(json::Value(true));

         // send suspend method asynchronously
         boost::shared_ptr<SessionInfo> state;
         if (pInfoPtr)
            state.reset(new SessionInfo(*pInfoPtr));

         server_core::sessions::sendMethodToSession(
                  pConnection->ioService(),
                  username,
                  "suspend_session",
                  params,
                  pid,
                  boost::bind(handleSessionRpcResponse, pConnection, _1, pid, state, opType),
                  boost::bind(handleSessionRpcError, pConnection, _1));
      }
   }
   else if (pInfoPtr)
   {
      if (opType == Kill || opType == Shutdown)
      {
         // the session has no pid/is not running, so simply delete its info
         Error error = destroySession(pInfoPtr->session);
         if (error)
            return error;
      }
   }

   return Success();
}

Error performOperationOnSessions(const std::vector<std::string>& sessionIds,
                                 SessionOperationType opType,
                                 const std::string& username,
                                 boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   bool launcherSessions = options().launcherSessionsEnabled();
   auto opFunc = launcherSessions ? doLauncherSessionOperation : doSessionOperation;

   // get the user's actual username from the auth name passed in
   core::system::User user;
   Error error = core::system::User::getUserFromIdentifier(username, user);
   if (error)
   {
      // fall back to this process user - these should match but
      // in some cases (proxy auth) they may not be mappable
      error = core::system::User::getUserFromIdentifier(core::system::effectiveUserId(), user);
      if (error)
      {
         LOG_ERROR(error);
         return error;
      }
   }
   std::string systemUsername = user.getUsername();

   std::vector<SessionInfo> sessions;
   error = getActiveSessionObjects(systemUsername, sessions);
   if (error)
      return error;

   BOOST_FOREACH(const std::string& sessionId, sessionIds)
   {
      const SessionInfo* currentInfoPtr = nullptr;

      // get the active session object for this particular session id
      // this can be null if it is not found, in which case the
      // session data can not be cleaned up (but the process can)
      BOOST_FOREACH(const SessionInfo& info, sessions)
      {
         if (info.session->id() == sessionId)
         {
            currentInfoPtr = &info;
            break;
         }
      }

      // do not return error - actual session operation is best effort
      error = opFunc(sessionId, currentInfoPtr, opType, systemUsername, pConnection);
      if (error)
         LOG_ERROR(error);
   }

   return Success();
}

Error createNewSession(const std::string& hostPageUrl,
                       const std::string& projectId,
                       const std::string& workingDir,
                       const json::Value& launchParams,
                       const std::string& workbench,
                       const std::string& path,
                       const std::string& name,
                       std::string* pNewSessionUrl,
                       std::string* pNewSessionId,
                       std::string* pNewProjectId)
{
   std::string sessionId;
   r_util::SessionScope scope;

   bool isJupyter = false;

   if (workbench == kWorkbenchJupyterLab)
   {
      // jupyter sessions do not store metadata on disk
      // so we do not need to create an ActiveSession object
      sessionId = r_util::generateScopeId();
      scope = r_util::SessionScope::jupyterLabSession(sessionId);
      isJupyter = true;
   }
   else if (workbench == kWorkbenchJupyterNotebook)
   {
      sessionId = r_util::generateScopeId();
      scope = r_util::SessionScope::jupyterNotebookSession(sessionId);
      isJupyter = true;
   }
   else if (workbench == kWorkbenchVSCode)
   {
      sessionId = r_util::generateScopeId();
      scope = r_util::SessionScope::vscodeSession(sessionId);
      copyVSCodeUserSettingsTemplate();
   }
   else // default to RStudio workbench
   {
      // allocate a new session
      using namespace r_util;
      ActiveSessions sessions(options().userScratchPath());

      // use the working dir as the project directory by default
      // use the special project "none" for the special empty project.
      std::string workingDirectory = workingDir;
      std::string project = projectId == kProjectNoneId ? kProjectNone : workingDirectory;

      // check if this is a new user, and if so, save first project template if available
      // and override starting project
      bool createProjectScope = false;
      FilePath firstProjectTemplate = copyFirstProjectTemplate();
      if (!firstProjectTemplate.isEmpty())
      {
         project = FilePath::createAliasedPath(firstProjectTemplate.getParent(),
                                               options().userHomePath());
         workingDirectory = project;
         createProjectScope = true;
      }

      // allocate a new session for the project
      Error error = sessions.create(project, workingDirectory, launchParams, true, &sessionId);
      if (error)
         return error;

      // get the session scope
      if (createProjectScope)
      {
         scope = r_util::SessionScope::fromProject(
                       project,
                       sessionId,
                       filePathToProjectId(options().userScratchPath(),
                                           options().sharedStoragePath()));

         if (pNewProjectId != nullptr)
            *pNewProjectId = scope.projectId().asString();
      }
      else
      {
         if (pNewProjectId != nullptr)
            *pNewProjectId = projectId;

         scope = r_util::SessionScope::fromProjectId(ProjectId(projectId), sessionId);
      }
   }

   // return the url
   *pNewSessionUrl = r_util::createSessionUrl(hostPageUrl, scope);

   // if this is a Jupyter notebook, we need to add the notebook path to the URL
   if (isJupyter && !path.empty() && !name.empty())
   {
      // all paths are resolved from the user's home path
      // construct a path representing the location of the notebook, relative to home
      // by stripping off the home path moniker
      boost::regex re("^~[\\/]?");
      std::string relativePath = boost::regex_replace(path, re, "");
      std::string notebookPath = (relativePath.empty() ? name : relativePath + "/" + name);

      if (workbench == kWorkbenchJupyterNotebook)
         *pNewSessionUrl += "notebooks/" + notebookPath;
      else
         *pNewSessionUrl += "lab/tree/" + notebookPath;
   }

   // optionally return the id
   if (pNewSessionId != nullptr)
   {
      *pNewSessionId = sessionId;
   }

   return Success();
}

Error updateSessionLaunchParams(const std::string& sessionId,
                                const core::json::Value& launchParams)
{
   using namespace r_util;
   ActiveSessions sessions(options().userScratchPath());
   boost::shared_ptr<ActiveSession> pSession = sessions.get(sessionId);

   if (launchParams.isObject())
   {
      pSession->setLaunchParameters(launchParams);
   }

   return Success();
}

Error getRecentProjects(core::json::Array* pRecentProjects)
{
   return session::workspaces::getRecentProjects(
            options().userHomePath(),
            options().userScratchPath(),
            options().sharedStoragePath(),
            pRecentProjects);
}

core::Error getSharedProjects(core::json::Array* pSharedProjects)
{
   return getSharedProjects(0, pSharedProjects);
}


Error getSharedProjects(int maxRecords,
                        core::json::Array* pSharedProjects)
{
   return session::workspaces::getSharedProjects(
            maxRecords,
            options().userHomePath(),
            options().userScratchPath(),
            options().sharedStoragePath(),
            pSharedProjects);
}


bool completeRecentlyPublishedRecord(
      std::set<std::pair<std::string,std::string> >* pObservedRecords,
      json::Object* pRecord)
{
   // alias the record for easier insertion
   json::Object& record = *pRecord;

   // get the appPath and account values
   std::string account, appPath, name;
   Error error = json::readObject(record,
                                  "account", account,
                                  "appPath", appPath,
                                  "name",    name);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   // ensure that appPath is aliased
   if (!boost::algorithm::starts_with(appPath, "~"))
   {
      appPath = FilePath::createAliasedPath(FilePath(appPath),
                                            options().userHomePath());
      record["appPath"] = appPath;
   }

   // ignore if already observed
   if (pObservedRecords->find(std::make_pair(name, appPath)) !=
       pObservedRecords->end())
      return false;

   // if this is rpubs then ignore it (we don't currently have a
   // means of getting the published url for RPubs)
   if (account == "rpubs")
      return false;

   // convert to directory path
   FilePath appDir = FilePath::resolveAliasedPath(
                              appPath, options().userHomePath());

   // exclude if it doesn't exist
   if (!appDir.exists())
      return false;

   if (!appDir.isDirectory())
      appDir = appDir.getParent();


   // see if it's associated with a project
   while (!appDir.isEmpty())
   {
      if (!r_util::projectFromDirectory(appDir).isEmpty())
      {
         std::string projectDir = FilePath::createAliasedPath(
                                       appDir, options().userHomePath());
         record["projectDirectory"] = projectDir;
         r_util::ProjectId projectId = projectToProjectId(
                                         options().userScratchPath(),
                                         options().sharedStoragePath(),
                                         projectDir);
         record["projectId"] = projectId.asString();
         break;
      }

      // next up
      appDir = appDir.getParent();
   }

   // add to observed set
   pObservedRecords->insert(std::make_pair(name, appPath));
   return true;
}

bool recordRecentlyPublishedField(
   const std::pair<std::string,std::string>& field,
   size_t maxRecords,
   std::set<std::pair<std::string,std::string> >* pObservedRecords,
   json::Object* pPendingRecord,
   json::Array* pRecords)
{
   // empty field may mean a record delimiter
   if (field.first.empty())
   {
      // if we have a pending record then add it
      if (!pPendingRecord->isEmpty())
      {
         // validate and complete record then add it
         if(completeRecentlyPublishedRecord(pObservedRecords, pPendingRecord))
            pRecords->push_back(*pPendingRecord);

         // clear for next record
         pPendingRecord->clear();

         // terminate if we are at the max
         if (pRecords->getSize() >= maxRecords)
            return false;
      }
   }
   // otherwise this is a non-empty field, insert it into the pending record
   else
   {
      pPendingRecord->insert(field.first, json::Value(field.second));
   }

   // continue parsing
   return true;
}

Error getRecentlyPublished(int maxRecords,
                           core::json::Array* pRecentlyPublished)
{
   // get the path to the rsconnect deployment history
   // (return an empty list if there is no history path)
   FilePath publishedDir = recentlyPublishedDir();
   if (publishedDir.isEmpty())
      return Success();

   // get the path to history.dcf
   FilePath historyFile = publishedDir.completeChildPath("history.dcf");
   if (!historyFile.exists())
      return Success();

   // read the dcf file
   std::string dcfFileContents;
   Error error = core::readStringFromFile(historyFile, &dcfFileContents);
   if (error)
      return error;

   // parse the records from it
   std::string userErrMsg;
   json::Object pendingRecordJson;
   std::set<std::pair<std::string, std::string> > observedRecords;
   error = text::parseDcfFile(dcfFileContents,
                              true,
                              boost::bind(recordRecentlyPublishedField,
                                _1,
                                maxRecords,
                                &observedRecords,
                                &pendingRecordJson,
                                pRecentlyPublished),
                              &userErrMsg);
   if (error)
      error.addProperty("message", userErrMsg);
   return error;
}

namespace {

bool noFilter(const FileInfo&)
{
   return true;
}

class FileChangeHandler : boost::noncopyable
{
public:
   FileChangeHandler()
   {
      activeSessionsDir_ = activeSessionsDir();
      recentProjectsDir_ = recentProjectsDir();
      userSettingsDir_ = userSettingsDir();
      sharedProjectsDir_ = sharedProjectsDir();
      recentlyPublishedDir_ = recentlyPublishedDir();
   }

   void onFilesChanged(
       const std::vector<core::system::FileChangeEvent>& changes,
       boost::function<void(const std::vector<ChangeType>&)> onChanges)
   {
      std::vector<ChangeType> changeTypes;
      BOOST_FOREACH(const core::system::FileChangeEvent& change, changes)
      {
         FilePath filePath(change.fileInfo().absolutePath());
         if (filePath.isWithin(activeSessionsDir_))
         {
            if (filePath.getParent() == activeSessionsDir_)
            {
               changeTypes.push_back(ChangeTypeSessions);
            }
            else if (filePath.getFilename() == "running"   ||
                     filePath.getFilename() == "executing" ||
                     filePath.getFilename() == "last-used")
            {
               changeTypes.push_back(ChangeTypeSessionStatus);
            }
         }
         else if (filePath.isWithin(recentProjectsDir_))
         {
            changeTypes.push_back(ChangeTypeRecentProjects);
         }
         else if (filePath.isWithin(userSettingsDir_))
         {
            changeTypes.push_back(ChangeTypeUserSettings);
         }
         else if (filePath.isWithin(sharedProjectsDir_))
         {
            changeTypes.push_back(ChangeTypeSharedProjects);
         }
         else if (filePath.isWithin(recentlyPublishedDir_))
         {
            changeTypes.push_back(ChangeTypeRecentlyPublished);
         }
         else
         {
            LOG_WARNING_MESSAGE("Unexpected path for workspaces file monitor: "
                                + filePath.getAbsolutePath());
         }
      }
      onChanges(changeTypes);
   }

private:
   FilePath activeSessionsDir_;
   FilePath recentProjectsDir_;
   FilePath userSettingsDir_;
   FilePath sharedProjectsDir_;
   FilePath recentlyPublishedDir_;
};

FileChangeHandler& fileChangeHandler()
{
   static FileChangeHandler instance;
   return instance;
}

void registerFileMonitor(const FilePath& filePath,
                         bool recursive,
                         core::system::file_monitor::Callbacks cb)
{
   if (!filePath.exists())
      return;

   core::system::file_monitor::registerMonitor(filePath,
                                               recursive,
                                               noFilter,
                                               cb);
}

} // anonymous namespace

std::ostream& operator<<(std::ostream& os, const ChangeType& type)
{
   switch (type)
   {
      case ChangeTypeSessions:
         os << "ChangeTypeSessions";
         break;
      case ChangeTypeSessionStatus:
         os << "ChangeTypeSessionStatus";
         break;
      case ChangeTypeRecentProjects:
         os << "ChangeTypeRecentProjects";
         break;
      case ChangeTypeUserSettings:
         os << "ChangeTypeUserSettings";
         break;
      case ChangeTypeSharedProjects:
         os << "ChangeTypeSharedProjects";
         break;
      case ChangeTypeRecentlyPublished:
         os << "ChangeTypeRecentlyPublished";
         break;
   }

   return os;
}

void monitorChanges(
    boost::function<void(const std::vector<ChangeType>&)> onChanges)
{
   // setup file monitor callbacks
   using namespace boost;
   core::system::file_monitor::Callbacks cb;
   cb.onRegistrationError = bind(core::log::logError, _1, ERROR_LOCATION);
   cb.onMonitoringError = cb.onRegistrationError;
   cb.onFilesChanged = bind(&FileChangeHandler::onFilesChanged,
                            &(fileChangeHandler()),
                            _1,
                            onChanges);

   // register monitoring
   registerFileMonitor(activeSessionsDir(), true, cb);
   registerFileMonitor(recentProjectsDir(), false, cb);
   registerFileMonitor(userSettingsDir(), false, cb);
   registerFileMonitor(sharedProjectsDir(), false, cb);
   registerFileMonitor(recentlyPublishedDir(), false, cb);
}

FilePath copyFirstProjectTemplate()
{
   bool newUser = false;

   FilePath userScratchPath = options().userScratchPath();
   if (userScratchPath.exists())
   {
      // if the lists directory has not yet been created,
      // this is a new user
      FilePath listsPath = userScratchPath.completeChildPath("monitored/lists");
      if (!listsPath.exists())
         newUser = true;
      else
      {
         // it's possible for the lists path to be created but have no children,
         // aside from the Jupyter list - this is possible if the user has only
         // used Jupyter but not logged into RStudio
         std::vector<FilePath> children;
         listsPath.getChildren(children);
         if (children.empty() || (children.size() == 1 && children.at(0).getFilename() == "notebooks"))
            newUser = true;
      }
   }
   else
   {
      // create the scratch path
      Error error = userScratchPath.ensureDirectory();
      if (error)
         LOG_ERROR(error);

      newUser = true;
   }

   if (newUser)
   {
      // this is a brand new user
      // check to see if there is a first project template
      if (!options().firstProjectTemplatePath().empty())
      {
         // copy the project template to the user's home dir
         FilePath templatePath = FilePath(options().firstProjectTemplatePath());
         if (templatePath.exists())
         {
            Error error = templatePath.copyDirectoryRecursive(
                     options().userHomePath().completeChildPath(templatePath.getFilename()));
            if (error)
               LOG_ERROR(error);
            else
            {
               FilePath firstProjPath = options().userHomePath().completeChildPath(
                        templatePath.getFilename()).completeChildPath(templatePath.getFilename() + ".Rproj");
               if (firstProjPath.exists())
                  return firstProjPath;
               else
                  LOG_WARNING_MESSAGE("Could not find first project path " + firstProjPath.getAbsolutePath() +
                                      ". Please ensure the template contains an Rproj file.");
            }
         }
      }
   }

   return FilePath();
}

} // namespace api
} // namespace workspaces
} // namespace session
} // namespace rstudio
