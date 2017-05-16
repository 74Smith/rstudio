/*
 * WorkspacesApi.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include "WorkspacesApi.hpp"

#include <core/BoostThread.hpp>
#include <core/Error.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/system/Environment.hpp>
#include <core/system/FileMonitor.hpp>
#include <core/system/Process.hpp>
#include <core/system/ShellUtils.hpp>
#include <core/text/DcfParser.hpp>

#include <session/SessionPidToContext.hpp>
#include <session/SessionWorkspaces.hpp>

#include "WorkspacesOptions.hpp"

#define kSessionTmpDir "/tmp/rstudio-rsession"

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
   if(!configDir.exists())
      return FilePath();

   // now the deployments dir (return nothing if it doesn't exist)
   FilePath publishedDir = configDir.childPath("R/connect/deployments");
   if (!publishedDir.exists())
      return FilePath();

   // return the path
   return publishedDir;
}

struct SessionInfo
{
   SessionInfo()
      : pid(""),
        session()
   {
   }

   std::string pid;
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

bool isProcessRunning(std::string& pid)
{
   core::system::ProcessOptions options;
   core::system::ProcessResult result;

   Error error = core::system::runCommand(shell_utils::sendStdErrToStdOut("ps --no-header " + pid),
                                          options,
                                          &result);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   std::string output = result.stdOut;
   boost::trim(output);

   // if there's no output, there's no process
   // running with the given pid
   return !output.empty();
}

void getActiveSessionObjects(const std::string& username, std::vector<SessionInfo>& outSessions)
{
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
      FilePath pidFile(std::string(kSessionTmpDir) + "/" + username + "-ds/" + projectId.id() + "/" + session->id() + ".pid");
      if (pidFile.exists())
      {
         sessionInfo.pid = readPid(pidFile);
      }

      // verify that the process exists
      // it is possible that it has gone down
      // but the pid file was not cleaned up
      if (!isProcessRunning(sessionInfo.pid))
      {
         sessionInfo.pid = "";
      }

      outSessions.push_back(sessionInfo);
   }
}

void handleSessionRpcResponse(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   const http::Response& response,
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
      core::system::ProcessResult result;
      Error error = core::system::runCommand(shell_utils::sendStdErrToStdOut("ps --no-header " + sessionInfo->pid),
                                             options,
                                             &result);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      std::string output = result.stdOut;
      boost::trim(output);

      if (output.empty())
      {
         success = true;
         break;
      }

      boost::this_thread::sleep(boost::posix_time::milliseconds(500));
   } while (++elapsedTries < 30);

   if (success)
   {
      Error error = sessionInfo->session->destroy();
      if (error)
      {
         LOG_ERROR(error);
      }
   }
   else
   {
      LOG_WARNING_MESSAGE(std::string("Could not clean up session directory after aborting session: process ") + sessionInfo->pid + " still running");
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
   const std::string& pid,
   const std::string& method,
   const json::Array& params,
   boost::shared_ptr<SessionInfo> sessionInfo)
{
   // build rpc call
   json::Object rpcJson;
   rpcJson["method"] = method;
   rpcJson["params"] = params;
   std::ostringstream ostr;
   json::write(rpcJson, ostr);

   // get the stream path
   FilePath streamPath = session::streamPathForPid(username, pid);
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
   pClient->execute(boost::bind(handleSessionRpcResponse, pConnection, _1, sessionInfo),
                    boost::bind(handleSessionRpcError, pConnection, _1));
}

void shutdownSessions(
   const std::vector<std::string>& sessionIds,
   const std::string& username,
   boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   std::vector<SessionInfo> sessions;
   getActiveSessionObjects(username, sessions);

   BOOST_FOREACH(const std::string& sessionId, sessionIds)
   {
      const SessionInfo* currentInfoPtr = NULL;

      BOOST_FOREACH(const SessionInfo& info, sessions)
      {
         if (info.session->id() == sessionId)
         {
            currentInfoPtr = &info;
            break;
         }
      }

      if (!currentInfoPtr)
      {
         // if the caller-specified session id does not match a running session
         // we do not attempt to do anything with it
         LOG_WARNING_MESSAGE("Could not shutdown unknown session with id " + sessionId + " for user " + username);
         continue;
      }

      if (!currentInfoPtr->pid.empty())
      {
         // the session has a pid/is running, so send the abort command

         // no next-project param
         json::Array params;
         params.push_back("");

         // send abort method
         boost::shared_ptr<SessionInfo> state(new SessionInfo(*currentInfoPtr));
         sendMethodToSession(pConnection,
                             username,
                             currentInfoPtr->pid,
                             "abort",
                             params,
                             state);
      }
      else
      {
         // the session has no pid/is not running, so simply delete its info
         Error error = currentInfoPtr->session->destroy();
         if (error)
         {
            LOG_ERROR(error);
         }
      }
   }
}

void killSessions(
   const std::vector<std::string>& sessionIds,
   const std::string& username)
{
   std::vector<SessionInfo> sessions;
   getActiveSessionObjects(username, sessions);

   BOOST_FOREACH(const std::string& sessionId, sessionIds)
   {
      const SessionInfo* currentInfoPtr = NULL;

      BOOST_FOREACH(const SessionInfo& info, sessions)
      {
         if (info.session->id() == sessionId)
         {
            currentInfoPtr = &info;
            break;
         }
      }

      if (!currentInfoPtr)
      {
         // if the caller-specified session id does not match a running session
         // we do not attempt to do anything with it
         LOG_WARNING_MESSAGE("Could not kill unknown session with id " + sessionId + " for user " + username);
         continue;
      }

      if (!currentInfoPtr->pid.empty())
      {
         // the session has a pid/is running, so forcefully kill it
         core::system::ProcessResult result;
         core::system::ProcessOptions options;

         // start by getting the process group id for the session
         Error error = core::system::runCommand(shell_utils::sendStdErrToStdOut("ps -o pgid --no-headers " + currentInfoPtr->pid),
                                                options,
                                                &result);

         if (error)
         {
            LOG_ERROR(error);
            continue;
         }

         std::string pgid = result.stdOut;
         boost::trim(pgid);

         // kill all processes in the process group obtained above
         error = core::system::runCommand(shell_utils::sendAllOutputToNull("kill -9 -" + pgid),
                                          options,
                                          &result);

         if (error)
         {
            LOG_ERROR(error);
            continue;
         }

         if (result.exitStatus != 0)
         {
            LOG_WARNING_MESSAGE(std::string("Attempted to kill process ") + currentInfoPtr->pid + " but exit code was " + boost::lexical_cast<std::string>(result.exitStatus));
            continue;
         }

         // now that the process is killed, delete its info
         error = currentInfoPtr->session->destroy();
         if (error)
         {
            LOG_ERROR(error);
         }
      }
      else
      {
         // the session has no pid/is not running, so simply delete its info
         Error error = currentInfoPtr->session->destroy();
         if (error)
         {
            LOG_ERROR(error);
         }
      }
   }
}

Error createNewSession(const std::string& hostPageUrl,
                       std::string* pNewSessionUrl)
{
   // allocate a new session
   using namespace r_util;
   std::string id;
   ActiveSessions sessions(options().userScratchPath());
   Error error = sessions.create(kProjectNone, "~", &id);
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
