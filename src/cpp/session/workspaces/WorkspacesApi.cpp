/*
 * WorkspacesApi.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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
#include <core/Error.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/system/Environment.hpp>
#include <core/system/FileMonitor.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/Process.hpp>
#include <core/system/ShellUtils.hpp>
#include <core/text/DcfParser.hpp>

#include <session/SessionPidToContext.hpp>
#include <session/SessionWorkspaces.hpp>

#include "WorkspacesOptions.hpp"

#define kSessionTmpDir "/tmp/rstudio-rsession"
#define kServerTmpDir  "/tmp/rstudio-rserver"

using namespace rstudio::core ;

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
   FilePath monitoredPath = options().userScratchPath().childPath(kMonitoredPath);
   if (!monitoredPath.exists())
      return FilePath();
   FilePath listsPath = monitoredPath.childPath(kListsPath);
   if (!listsPath.exists())
      return FilePath();

   return listsPath;
}

// return the directory where user settings are stored
// (returns an empty FilePath if the directory doesn't exist)
FilePath userSettingsDir()
{
   using namespace core;
   FilePath monitoredPath = options().userScratchPath().childPath(kMonitoredPath);
   if (!monitoredPath.exists())
      return FilePath();
   FilePath userSettingsPath = monitoredPath.childPath(kUserSettingsDir);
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
      configDir = options().userHomePath().childPath(".config");
   }

   // if it doesn't exist return nothing
   if (!configDir.exists())
      return FilePath();

   // find the rsconnect deployment folder
   FilePath publishedDir = configDir.childPath("R/rsconnect/deployments");
   if (!publishedDir.exists())
   {
      // older versions of the rsconnect package use the 'connect' folder, so
      // check there if we didn't find the 'rsconnect' folder
      publishedDir = configDir.childPath("R/connect/deployments");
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

} // anonymous namespace


json::Object getConfig()
{
   json::Object configJson;
   configJson["reuseSessionsForProjectLinks"] =
         workspaces::getReuseSessionsForProjectLinks(
                                       options().userScratchPath());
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

Error getActiveSessionObjects(const std::string& username, std::vector<SessionInfo>& outSessions)
{
   // get the user's actual username from the auth name passed in
   core::system::user::User user;
   Error error = core::system::user::userFromUsername(username, &user);
   if (error)
   {
      // if we can't get the user details, we can't reliably fetch their session details
      LOG_ERROR(error);
      return error;
   }
   std::string systemUsername = user.username;

   std::vector<boost::shared_ptr<r_util::ActiveSession> > sessions = r_util::ActiveSessions(options().userScratchPath()).
                                                                                              list(options().userHomePath(),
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
      // depending on how the session was launched,
      // its pid file can be in two separate locations
      // the first case is for empty projects, otherwise form 2 is used
      FilePath pidFile(std::string(kSessionTmpDir) + "/" + systemUsername + "-ds/" + projectId.id() + "/" + session->id() + ".pid");
      FilePath pidFile2(std::string(kSessionTmpDir) + "/" + systemUsername + "-ds/" + projectId.asString() + "/" + session->id() + ".pid");
      if (pidFile.exists() || pidFile2.exists())
      {
         FilePath existingPidFile = pidFile.exists() ? pidFile : pidFile2;

         sessionInfo.pidStr = readPid(existingPidFile);
         pid_t pid = safe_convert::stringTo<pid_t>(sessionInfo.pidStr, 0);
         if (pid != 0)
         {
            sessionInfo.pid = pid;
         }
         else
         {
            LOG_WARNING_MESSAGE("Pid read from file " + existingPidFile.absolutePath() + " was invalid: " + sessionInfo.pidStr);
            return systemError(ESRCH, ERROR_LOCATION);
         }

         // verify that the process exists
         // it is possible that it has gone down
         // but the pid file was not cleaned up
         if (!core::system::isProcessRunning(sessionInfo.pid.get()))
         {
            sessionInfo.pid = boost::none;
         }
      }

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
   std::string rootDir = options().sharedStoragePath().absolutePath();
   if (rootDir.empty())
      rootDir = kServerTmpDir;

   FilePath activeSessionsDir = FilePath(rootDir).childPath("sessions").childPath(system::username());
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
   boost::shared_ptr<SessionInfo> sessionInfo)
{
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
      LOG_WARNING_MESSAGE(std::string("Could not clean up session directory after aborting session: process ") + sessionInfo->pidStr + " still running");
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

void sendMethodToSession(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   const std::string& username,
   const std::string& method,
   const json::Array& params,
   pid_t pid,
   boost::shared_ptr<SessionInfo> sessionInfo)
{
   // build rpc call
   json::Object rpcJson;
   rpcJson["method"] = method;
   rpcJson["params"] = params;
   std::ostringstream ostr;
   json::write(rpcJson, ostr);

   // get the stream path
   std::string pidStr = safe_convert::numberToString<pid_t>(pid);
   FilePath streamPath = session::streamPathForPid(username, pidStr);
   if (streamPath.empty())
   {
      return;
   }

   // send http request asynchronously to the session
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(pConnection->ioService(), streamPath));
   http::Request& sessionRequest = pClient->request();
   sessionRequest.setMethod("POST");
   sessionRequest.setUri("/rpc/" + method);
   sessionRequest.setHeader("Accept", "application/json");
   sessionRequest.setHeader("Connection", "close");
   sessionRequest.setContentType("application/json");
   sessionRequest.setBody(ostr.str());
   pClient->execute(boost::bind(handleSessionRpcResponse, pConnection, _1, pid, sessionInfo),
                    boost::bind(handleSessionRpcError, pConnection, _1));
}

std::string readPid(const core::FilePath& pidFilePath)
{
   using namespace rstudio::core;

   std::string pid;
   Error error = core::readStringFromFile(pidFilePath, &pid);
   if (error)
      LOG_ERROR(error);

   return boost::algorithm::trim_copy(pid);
}

bool findPidFile(int level,
                 const FilePath& file,
                 const std::string& fileToFind,
                 boost::shared_ptr<FilePath> *pPath)
{
   if (file.filename() == fileToFind)
   {
      (*pPath).reset(new FilePath(file.absolutePath()));
      return false;
   }

   return true;
}

pid_t findSessionPid(const std::string& sessionId,
                     const std::string& username)
{
   boost::shared_ptr<FilePath> filePath;

   FilePath pidDir(std::string(kSessionTmpDir) + "/" + username + "-ds");
   if (pidDir.exists())
   {
      pidDir.childrenRecursive(boost::bind(findPidFile,
                                           _1,
                                           _2,
                                           sessionId + ".pid",
                                           &filePath));

      if (filePath)
      {
         std::string pidStr = readPid(*filePath);
         pid_t pid = safe_convert::stringTo<pid_t>(pidStr, -1);
         return pid;
      }
   }

   return -1;
}

Error performOperationOnSessions(const std::vector<std::string>& sessionIds,
                                 SessionOperationType opType,
                                 const std::string& username,
                                 boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   std::vector<SessionInfo> sessions;
   Error error = getActiveSessionObjects(username, sessions);
   if (error)
      return error;

   BOOST_FOREACH(const std::string& sessionId, sessionIds)
   {
      const SessionInfo* currentInfoPtr = NULL;

      // get the active session object for this particular session id
      // if there is not one, currentInfoPtr will remain null and we
      // will not attempt to tear down the session data
      BOOST_FOREACH(const SessionInfo& info, sessions)
      {
         if (info.session->id() == sessionId)
         {
            currentInfoPtr = &info;
            break;
         }
      }

      pid_t pid = -1;

      if (!currentInfoPtr)
      {
         // if we could not find any active session data for this session id
         // it is likely the data was cleaned up by a different workspaces executable
         // try to find the pid of the session, and if we find it proceed to cleanup
         // the session processes, but do not do any cleanup of session data since it's already gone
         core::system::user::User user;
         Error error = core::system::user::userFromUsername(username, &user);
         if (error)
         {
            // if we can't get the user details, we can't reliably fetch their pid info
            LOG_ERROR(error);
            return error;
         }
         std::string systemUsername = user.username;

         pid = findSessionPid(sessionId, systemUsername);
      }
      else if (currentInfoPtr->pid)
         pid = currentInfoPtr->pid.get();

      if (pid > 0)
      {
         // the session has a pid/is running, so perform the requested operation
         if (opType == Shutdown)
         {
            // no next-project param
            json::Array params;
            params.push_back("");

            // send abort method asynchronously
            boost::shared_ptr<SessionInfo> state;
            if (currentInfoPtr)
               state.reset(new SessionInfo(*currentInfoPtr));

            sendMethodToSession(pConnection,
                                username,
                                "abort",
                                params,
                                pid,
                                state);
         }
         else if (opType == Kill)
         {
            // kill all of the session's child processes
            Error error = system::terminateChildProcesses(pid, SIGKILL);
            if (error)
            {
               LOG_ERROR(error);
               continue;
            }

            // then kill the session itself
            if (::kill(pid, SIGKILL) == -1)
            {
               LOG_ERROR(systemError(errno, ERROR_LOCATION));
               continue;
            }

            // now that the process is killed, delete its info
            if (currentInfoPtr)
            {
               error = destroySession(currentInfoPtr->session);
               if (error)
                  LOG_ERROR(error);
            }
         }
      }
      else if (currentInfoPtr)
      {
         // the session has no pid/is not running, so simply delete its info
         Error error = destroySession(currentInfoPtr->session);
         if (error)
            LOG_ERROR(error);
      }
   }

   return Success();
}

Error createNewSession(const std::string& hostPageUrl,
                       std::string* pNewSessionUrl)
{
   // allocate a new session
   using namespace r_util;
   std::string id;
   ActiveSessions sessions(options().userScratchPath());

   Error error = sessions.create(kProjectNone, "~", true, &id);
   if (error)
      return error;

   // get the session scope
   r_util::SessionScope scope = r_util::SessionScope::projectNone(id);

   // return the url
   *pNewSessionUrl = r_util::createSessionUrl(hostPageUrl, scope);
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
                                  "account", &account,
                                  "appPath", &appPath,
                                  "name",    &name);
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
      appDir = appDir.parent();


   // see if it's associated with a project
   while (!appDir.empty())
   {
      if (!r_util::projectFromDirectory(appDir).empty())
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
      appDir = appDir.parent();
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
      if (!pPendingRecord->empty())
      {
         // validate and complete record then add it
         if(completeRecentlyPublishedRecord(pObservedRecords, pPendingRecord))
            pRecords->push_back(*pPendingRecord);

         // clear for next record
         pPendingRecord->clear();

         // terminate if we are at the max
         if (pRecords->size() >= maxRecords)
            return false;
      }
   }
   // otherwise this is a non-empty field, insert it into the pending record
   else
   {
      pPendingRecord->insert(field);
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
   if (publishedDir.empty())
      return Success();

   // get the path to history.dcf
   FilePath historyFile = publishedDir.childPath("history.dcf");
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
            if (filePath.parent() == activeSessionsDir_)
            {
               changeTypes.push_back(ChangeTypeSessions);
            }
            else if (filePath.filename() == "running"   ||
                     filePath.filename() == "executing" ||
                     filePath.filename() == "last-used")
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
                                + filePath.absolutePath());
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


} // namespace api
} // namespace workspaces
} // namespace session
} // namespace rstudio
