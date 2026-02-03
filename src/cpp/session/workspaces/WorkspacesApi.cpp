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
#include <memory>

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
#include <core/DistributedEvents.hpp>

#include <server_core/sessions/SessionPidToContext.hpp>
#include <server_core/launcher/LauncherConstants.hpp>

#include <session/SessionWorkspaces.hpp>
#include <r/session/RSession.hpp>

#include "WorkspacesOptions.hpp"
#include "WorkspacesServer.hpp"

#define kServerTmpDirEnvVar "RS_SERVER_TMP_DIR"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace session {
namespace workspaces {
namespace api {

namespace {

std::set<std::string> s_initInProgressSessions;

std::vector<boost::shared_ptr<r_util::ActiveSession>> s_invalidSessions;
boost::posix_time::ptime s_invalidSessionsTime;
boost::mutex s_invalidSessionsMutex;


Error activeSessions(std::unique_ptr<r_util::ActiveSessions>* pActiveSessions)
{
   using namespace rstudio::core::r_util;
   using namespace rstudio::core::system;

   FilePath scratchPath = options().userScratchPath();

   std::shared_ptr<IActiveSessionsStorage> storage;
   if (options().sessionUseFileStorage())
   {
      LOG_DEBUG_MESSAGE("Using session file storage with scratchPath from api: " + scratchPath.getAbsolutePath());
      storage.reset(new FileActiveSessionsStorage(scratchPath, session::filePathToProjectId(options().userScratchPath(), options().sharedStoragePath())));
   }
   else
   {
      LOG_DEBUG_MESSAGE("Using rpc session storage with scratchPath from api: " + scratchPath.getAbsolutePath());
      User user;
      Error error = User::getCurrentUser(user);
      if (error)
         return error;

      storage.reset(new r_util::RpcActiveSessionsStorage(user, scratchPath, r_util::RpcActiveSessionsStorage::getDefaultRpcFunc()));
   }


   pActiveSessions->reset(new ActiveSessions(storage, scratchPath));

   return Success();
}

// return the path of the directory containing active session storage
Error activeSessionsDir(FilePath* pSessionDir)
{
   std::unique_ptr<r_util::ActiveSessions> sessions;
   Error error = activeSessions(&sessions);
   if (error)
      return error;

   *pSessionDir = sessions->storagePath();
   return Success();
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

FilePath pwbRecentProjectsDir()
{
   return options().pwbUserDataDir().completeChildPath("recent_projects");
}

std::string expandTilde(std::string path)
{
   if (boost::algorithm::starts_with(path, "~"))
      path = options().userHomePath().getAbsolutePath() + path.substr(1);
   return path;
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

void copyCodeServerUserSettingsTemplate(const std::string& context, const std::string& filename, const core::FilePath& dataDir)
{
   // load user settings template
   FilePath templatePath(filename);
   if (!templatePath.exists())
      return;

   std::string templateContents;
   Error error = core::readStringFromFile(templatePath, &templateContents);
   if (error)
   {
      error.addProperty("description",
                        "Could not copy " + filename + " template settings: "
                        "could not read " + filename + " file from " + templatePath.getAbsolutePath());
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
                        "Could not copy " + filename + " template settings: "
                        "invalid JSON in " + templatePath.getAbsolutePath());
      LOG_ERROR(error);
      return;
   }

   // load user settings if it exists - create it if not
   FilePath userDir = dataDir.completePath("User");
   error = userDir.ensureDirectory();
   if (error)
   {
      error.addProperty("description",
                        "Could not copy " + filename + " template settings: "
                        "could not create user settings directory " + userDir.getAbsolutePath());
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
                           "Could not copy " + filename + " template settings: "
                           "could not create user settings file " + userSettings.getAbsolutePath());
         LOG_ERROR(error);
         return;
      }
   }

   std::string userSettingsContents;
   error = core::readStringFromFile(userSettings, &userSettingsContents);
   if (error)
   {
      error.addProperty("description",
                        "Could not copy " + filename + " template settings: "
                        "could not read user settings at " + userSettings.getAbsolutePath());
      LOG_ERROR(error);
      return;
   }

   json::Object userSettingsObj;
   error = userSettingsObj.parse(userSettingsContents);
   if (error)
   {
      error.addProperty("description",
                        "Could not copy " + filename + " template settings: "
                        "invalid user settings at " + userSettings.getAbsolutePath());
      LOG_ERROR(error);
      return;
   }

   json::Object mergedSettings = json::Object::mergeObjects(settingsObj, userSettingsObj);
   std::string newSettingsContent = mergedSettings.writeFormatted();

   error = core::writeStringToFile(userSettings, newSettingsContent);
   if (error)
   {
      error.addProperty("description",
                        "Could not copy " + filename + " settings: "
                        "could not write new user settings at " + userSettings.getAbsolutePath());
      LOG_ERROR(error);
      return;
   }
}

bool isRSessionSuccessCode(int exitCode)
{
   return exitCode == 0 || exitCode == EX_CONTINUE || exitCode == EX_FORCE || exitCode == EX_SUSPEND_RESTART_LAUNCHER_SESSION;
}

int getExitCode(const json::Object& jobObj)
{
   int exitCode = 0;

   if (jobObj.find("exitCode") != jobObj.end())
   {
      Error error = json::getOptionalParam(jobObj, "exitCode", 0, &exitCode);
      if (error)
      {
         error.addProperty("description", "reading exitCode from job");
         LOG_ERROR(error);
      }
   }
   return exitCode;
}

core::Error getJobTimeProperty(const json::Object& jobObj, const std::string& propName, boost::posix_time::ptime* submissionTime)
{
   std::string submissionTimeStr;
   Error error = json::getOptionalParam(jobObj, propName, std::string(), &submissionTimeStr);
   if (error)
      return error;

   if (!submissionTimeStr.empty() && date_time::parseUtcTimeFromIso8601String(submissionTimeStr, submissionTime))
      return Success();
   return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
}

void emitSessionExitedEvent(const std::string& id, const std::string& editor,
                            const std::string& state,
                            const boost::posix_time::ptime& started,
                            const boost::posix_time::ptime& finished)
{
   LOG_DEBUG_MESSAGE("Sending sessionExit event, id: " + id + ", editor: " +
                     editor + ", state: " + state + ", duration: " +
                     to_simple_string(finished - started));

   using server_core::sessions::SessionExit;
   Error error = distributed_events::emitDistributedEvent(
      kDistEvtTargetServer,
      kDistEvtTargetSession,
      DistributedEvent(DistEvtSessionExit,
                       SessionExit(core::system::username(),
                                   editor, state, started,
                                   finished).toJson(),
                       "workspaces"));
   if (error)
   {
      error.addProperty("description", "Failed to send sessionExit event");
      LOG_ERROR(error);
   }
}

bool updateActivityStateFromJobStatus(r_util::ActiveSession& activeSession,
                                      const std::string& activityState,
                                      const std::string& newState,
                                      const std::string& jobStatus,
                                      const bool updateTime,
                                      const json::Object& job = json::Object())
{
   if (activityState != newState)
   {
      if (r_util::ActiveSession::isExitedState(activityState))
         LOG_WARNING_MESSAGE("Unexpected job launcher status received: " + jobStatus + " when in activityState: " + activityState + " new state: " + newState + " for: " + activeSession.id());
      else
         LOG_DEBUG_MESSAGE("Updating activityState to: " + newState + " for launcher job status: " + jobStatus + " with previous state: " + activityState + " for: " + activeSession.id());
      activeSession.setActivityState(newState, updateTime);

      if (r_util::ActiveSession::isExitedState(newState))
      {
         // Make a best-effort attempt to derive meaningful start and end times
         // from Launcher's metadata so we can compute the duration of the
         // session.
         //
         // Note that this is a bit misleading as written: it excludes time the
         // job spent pending, and also assumes that the last update was made
         // when the job transitioned to the exited state.
         boost::posix_time::ptime started;
         boost::posix_time::ptime finished;
         getJobTimeProperty(job, "submissionTime", &started);
         getJobTimeProperty(job, "lastUpdateTime", &finished);
         emitSessionExitedEvent(activeSession.id(), activeSession.editor(),
                                newState, started, finished);
      }

      return true;
   }
   return false;
}

// Unlike with launcher jobs, for local sessions, we can reuse the same session id and so can transition out of an exited state
void updateActivityStateFromSessionStatus(r_util::ActiveSession& activeSession, const std::string& activityState,
                                          const std::string& newState, const std::string& sessionStatus, const bool updateTime)
{
   if (activityState != newState)
   {
      LOG_DEBUG_MESSAGE("Updating activityState to: " + newState + " for session status: " + sessionStatus + " with previous state: " + activityState + " for: " + activeSession.id());
      activeSession.setActivityState(newState, updateTime);
      sessionEvents().onSessionChanged();
   }
}

void emitInitSessionEvent(const r_util::ActiveSession& activeSession)
{
   std::string sessionId = activeSession.id();
   std::string editor = activeSession.editor();
   LOG_DEBUG_MESSAGE("Sending initSession event for: " + sessionId + " editor: " + editor);

   s_initInProgressSessions.insert(sessionId);

   server_core::sessions::InitSession initEvent(core::system::username(), sessionId, editor);
   json::Object initEventJson = initEvent.toJson();
   DistributedEvent event(DistEvtInitSession, initEventJson, "workspaces");
   // Using targetType=Session here so it gets handled even on the main rserver node
   Error error = distributed_events::emitDistributedEvent(kDistEvtTargetServer, kDistEvtTargetSession, event);
   if (error)
   {
      error.addProperty("description", "Failed to send initSession event");
      LOG_ERROR(error);
      s_initInProgressSessions.erase(sessionId);
   }
}

bool updateActiveSessionFromJobStatus(r_util::ActiveSession& activeSession, const std::string& jobStatus,
                                      const std::string& sessionId, const json::Object& jobObj, const std::string& activityState,
                                      const boost::posix_time::ptime& sessionStatusTime)
{
   using namespace core::r_util;
   std::string editor = activeSession.editor();
   bool isRSession = editor == kWorkbenchRStudio;
   bool anyChanges = false;

   if (jobStatus == "Pending")
   {
      // When the session is resuming, it may be in suspended or an exited state
      if (activityState == kActivityStateLaunching || ActiveSession::isExitedState(activityState))
         anyChanges = updateActivityStateFromJobStatus(activeSession, activityState, kActivityStatePending, jobStatus, false);
      else if (activityState != kActivityStatePending && !ActiveSession::isTransitionState(activityState))
         LOG_WARNING_MESSAGE("Job launcher returned 'Pending' status for session: " + sessionId + " with activityState: " + activityState);
   }
   else if (jobStatus == "Running")
   {
      std::string newState = activityState == kActivityStateRunning || (isRSession && activeSession.running()) ? kActivityStateRunning : kActivityStateStarting;
      std::string curState = activityState;
      boost::posix_time::ptime jobSubmissionTime;
      core::Error jobError = getJobTimeProperty(jobObj, "submissionTime", &jobSubmissionTime);
      if (jobError)
      {
         jobSubmissionTime = boost::posix_time::microsec_clock::universal_time();
         LOG_ERROR(jobError);
      }

      // Move the state forward from Launching/Pending/Suspended to Starting or Running when the job launcher says the session process is running
      // Don't switch it from Saved, Ended, or Suspended to Running unless the job started more recently than it was suspended.
      if (activityState != newState &&
          !ActiveSession::isTransitionState(activityState) &&
          (!isRSession || !ActiveSession::isSessionEndedState(activityState) || activeSession.lastStateUpdatedTime() < jobSubmissionTime))
      {
         if (activityState != kActivityStatePending &&
             activityState != kActivityStateLaunching &&
             activityState != kActivityStateStarting &&
             activityState != kActivityStateSuspended)
            LOG_WARNING_MESSAGE("Job launcher returned 'Running' status for session: " + sessionId + " with activityState: " + activityState);
         else
            LOG_DEBUG_MESSAGE("Job launcher returned 'Running' status for session: " + sessionId + " with activityState: " + activityState);

         if (ActiveSession::isSessionEndedState(activityState))
         {
            boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
            boost::posix_time::time_duration timeSinceExit = now - activeSession.lastStateUpdatedTime();
            boost::posix_time::time_duration timeSinceSubmit = now - jobSubmissionTime;

            LOG_DEBUG_MESSAGE("Reactivating session that exited because job new job is running: " + std::to_string(timeSinceExit.seconds()) + " seconds since exiting and " +
                              std::to_string(timeSinceSubmit.seconds()) + " since it was started");
         }

         anyChanges = updateActivityStateFromJobStatus(activeSession, activityState, newState, jobStatus, true);
         curState = newState;
      }

      if (options().launcherSessionsEnabled())
      {
         // The first time we see the job running, tell rserver to get the session endpoints and
         // send an SessionStatusUpdate rpc request when that completes or fails.
         // This is required for jupyter/vscode to go from starting/running. For R sessions we may detect
         // the session as running from the flag in the metadata.
         bool initInProgress = s_initInProgressSessions.find(activeSession.id()) != s_initInProgressSessions.end();
         if (newState == kActivityStateStarting && !initInProgress && !ActiveSession::isSessionEndedState(curState))
         {
            emitInitSessionEvent(activeSession);
         }
      }
   }
   else if (jobStatus == "Finished")
   {
      int exitCode = getExitCode(jobObj);
      bool staleJob = false;

      // If the session is in a starting or running state, we might not have the job that corresponds to that state.
      if (isRSession &&
          (activityState == kActivityStateResuming  || activityState == kActivityStateStarting ||
           activityState == kActivityStateLaunching || activityState == kActivityStateRunning))
      {
         boost::posix_time::ptime jobFinishedTime;
         core::Error jobError = getJobTimeProperty(jobObj, "lastUpdateTime", &jobFinishedTime);
         if (jobError)
         {
            jobFinishedTime = boost::posix_time::microsec_clock::universal_time();
            LOG_ERROR(jobError);
         }
         if (activeSession.lastStateUpdatedTime() > jobFinishedTime)
         {
            LOG_DEBUG_MESSAGE("Ignoring stale job in Finished state with more recent session in: " + activityState);
            staleJob = true;
         }
      }

      // Distinguish between jobs that finished gracefully (i.e. with normal
      // exit codes or due to SIGTERM) from those that genuinely failed.
      std::string newState = kActivityStateFinished;
      if (exitCode != 0 && exitCode != 143)
      {
         if (!isRSession || !isRSessionSuccessCode(exitCode))
         {
            LOG_DEBUG_MESSAGE("Job with status 'Finished' and exit code " +
                              std::to_string(exitCode) + " marked as 'Failed'");
            newState = kActivityStateFailed;
         }
      }

      if (isRSession && isRSessionSuccessCode(exitCode))
      {
         // The R session was successfully saved so go ahead and mark it suspended now
         if ((activityState == "" && activeSession.suspendSize() > 0) || activityState == kActivityStateSaved || activityState == kActivityStateSuspending || activityState == kActivityStateSuspended)
            newState = kActivityStateSuspended;
      }

      if (!staleJob)
         anyChanges = updateActivityStateFromJobStatus(activeSession, activityState, newState, jobStatus, true, jobObj);
   }
   else if (jobStatus == "Canceled")
   {
      anyChanges = updateActivityStateFromJobStatus(activeSession, activityState, kActivityStateCanceled, jobStatus, true, jobObj);
   }
   else if (jobStatus == "Failed")
   {
      anyChanges = updateActivityStateFromJobStatus(activeSession, activityState, kActivityStateFailed, jobStatus, true, jobObj);
   }
   else if (jobStatus == "Killed")
   {
      anyChanges = updateActivityStateFromJobStatus(activeSession, activityState, kActivityStateKilled, jobStatus, true, jobObj);
   }
   else
      LOG_WARNING_MESSAGE("Unrecognized job status: " + jobStatus + " for sessionId " + sessionId + " with activityState: " + activityState);

   return anyChanges;
}

bool hasTag(const std::string& tagToFind, const std::string& actualTag)
{
   return actualTag.find(tagToFind) != std::string::npos;
}

bool getTagsFromJob(const json::Object& jobObj, std::vector<std::string>* pTags)
{
   json::Array tagsArray;
   Error error = json::readObject(jobObj, "tags", tagsArray);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   tagsArray.toVectorString(*pTags);

   return true;
}

bool getSessionIdFromJob(const json::Object& jobObj, std::string& sessionId, std::string& projectId)
{
   std::vector<std::string> tags;
   if (!getTagsFromJob(jobObj, &tags))
      return false;

   auto iter = std::find_if(tags.begin(),
                            tags.end(),
                            boost::bind<bool>(hasTag, kSessionIdTag, _1));
   if (iter == tags.end())
      return false;

   std::string tag = *iter;
   projectId = tag.substr(tag.size() - 16, 8);
   sessionId = tag.substr(tag.size() - 8);

   return true;
}

// Looks for the most recently submitted job for the provided session id. If there is one, true is
// returned along with the matching job in the pJobObj parameter.
bool findJobForSessionId(const json::Array& jobs, const std::string& sessionId, json::Object* pJobObj)
{
   boost::posix_time::ptime jobSubmissionTime;
   bool sessionJobFound = false;

   // Look for the most recently submitted job for this session
   for (const json::Value& val : jobs)
   {
      if (!val.isObject())
         continue;

      json::Object nextObj = val.getObject();
      std::string jobSessionId, jobProjectId;
      // If this job was used for this session
      if (getSessionIdFromJob(nextObj, jobSessionId, jobProjectId) && jobSessionId == sessionId)
      {
         boost::posix_time::ptime nextSubmissionTime;
         std::string submissionTimeStr;

         Error error = json::getOptionalParam(nextObj, "submissionTime", std::string(), &submissionTimeStr);
         if (error)
         {
            LOG_ERROR_MESSAGE("JSON error reading submissionTime in findJobForSessionId for session: " + sessionId);
            continue;
         }

         if (submissionTimeStr.empty())
         {
            LOG_ERROR_MESSAGE("Job object missing submissionTime in findJobForSessionId for session: " + sessionId);
            continue;
         }
         if (!date_time::parseUtcTimeFromIso8601String(submissionTimeStr, &nextSubmissionTime))
         {
            LOG_ERROR_MESSAGE("Unable to parse job submission time: " + submissionTimeStr + " for session: " + sessionId);
            continue;
         }
         // Select the first job, or the one submitted most recently
         if (!sessionJobFound || nextSubmissionTime > jobSubmissionTime)
         {
            sessionJobFound = true;
            jobSubmissionTime = nextSubmissionTime;
            *pJobObj = nextObj;
         }
      }
   }
   return sessionJobFound;
}

void updateURLForNotebook(const json::Object& jobObj, r_util::SessionScope& scope, core::json::Object* pSessionJson)
{
   std::vector<std::string> tags;
   if (!getTagsFromJob(jobObj, &tags))
      return;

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
      if (scope.isJupyterNotebook())
         (*pSessionJson)["url"] = (*pSessionJson)["url"].getString() + "notebooks/" + notebook;
      else
         (*pSessionJson)["url"] = (*pSessionJson)["url"].getString() + "lab/tree/" + notebook;
   }
}

std::string getJobNameFromJob(const json::Object& jobObj, std::vector<std::string>& tags)
{
   // get session name
   auto iter = std::find_if(tags.begin(), tags.end(), boost::bind<bool>(hasTag, kLauncherRSessionNameTag, _1));
   if (iter == tags.end())
   {
      LOG_ERROR_MESSAGE("Session job missing missing name tag");
      return std::string();
   }

   std::string nameTag = *iter;
   std::string jobName = nameTag.substr(nameTag.find(":") + 1);
   return jobName;
}

Error destroySession(const boost::shared_ptr<r_util::ActiveSession>& session)
{
   using namespace r_util;

   if (!session)
      return Success();

   // get session properties before destroying the session
   std::string editor = session->editor();
   std::string sessionId = session->id();

   // destroy user session data
   Error error = session->destroy();
   if (error)
      return error;

   if (editor == kWorkbenchRStudio)
   {
      // destroy system session data
      std::string rootDir = options().sharedStoragePath().getAbsolutePath();
      if (rootDir.empty())
         rootDir = core::system::getenv(kServerTmpDirEnvVar);

      FilePath activeSessionsDir = FilePath(rootDir).completeChildPath("sessions").completeChildPath(system::username());
      boost::shared_ptr<GlobalActiveSession> globalActiveSession =
            GlobalActiveSessions(activeSessionsDir).get(sessionId);

      if (globalActiveSession)
      {
         error = globalActiveSession->destroy();
         if (error)
            return error;
      }
   }

   return Success();
}

void cullInvalidSessions(const std::vector<boost::shared_ptr<r_util::ActiveSession>>& invalidSessions)
{
   if (invalidSessions.size() > 0)
   {
      LOCK_MUTEX(s_invalidSessionsMutex)
      {
         bool addedAny = false;
         for (boost::shared_ptr<r_util::ActiveSession> newSession : invalidSessions)
         {
            bool found = false;
            for (boost::shared_ptr<r_util::ActiveSession> oldSession : s_invalidSessions)
            {
                if (oldSession->id() == newSession->id())
                {
                   found = true;
                   break;
                }
            }
            if (!found)
            {
               LOG_DEBUG_MESSAGE("Adding session: " + newSession->id() + " to list to be culled later");
               s_invalidSessions.push_back(newSession);
               addedAny = true;
            }
         }
         if (addedAny)
            s_invalidSessionsTime = boost::posix_time::microsec_clock::universal_time();
      }
      END_LOCK_MUTEX
   }
}

FilePath getSettingsFileFromProfileDirOrXdg(const std::string& profileDir, const std::string& defaultFile)
{
   // If a profile directory is explicitly specified, check there first
   if (!profileDir.empty())
   {
      // Check for settings.json in the profile directory
      core::FilePath path = core::FilePath(profileDir).completeChildPath("settings.json");
      if (path.exists())
      {
         LOG_DEBUG_MESSAGE("Merging settings template from profile dir: " + path.getAbsolutePath());
         return path;
      }

      // Check for the default file in the profile directory
      path = core::FilePath(profileDir).completeChildPath(defaultFile);
      if (path.exists())
      {
         LOG_DEBUG_MESSAGE("Merging settings template from profile dir: " + path.getAbsolutePath());
         return path;
      }
   }

   // Fall back to searching XDG_CONFIG_DIRS
   FilePath xdgPath = core::system::xdg::systemConfigFile(defaultFile);
   LOG_DEBUG_MESSAGE("Merging settings template from XDG: " + xdgPath.getAbsolutePath());
   return xdgPath;
}


bool validPwbProject(const core::json::Object& projMetadata)
{
   std::string workspace, path;

   Error error = json::getOptionalParam(projMetadata, "workspace", std::string(), &workspace);
   if (error)
      return false;

   if (!workspace.empty())
   {
      if (!FilePath(expandTilde(workspace)).exists())
      {
         LOG_DEBUG_MESSAGE("Invalid recent project: workspace file: " + workspace + " does not exist");
         return false;

      }
   }
   error = json::getOptionalParam(projMetadata, "path", std::string(), &path);
   if (error)
      return false;

   if (!path.empty())
   {
      auto fullPath = expandTilde(path);
      // it could be a code workspace if it's not a directory
      if (!FilePath(fullPath).isDirectory() && !boost::ends_with(fullPath, ".code-workspace"))
      {
         // we are assuming that the .code-workspace file hasn't been tampered with,
         // even though we don't read it in workbench
         LOG_DEBUG_MESSAGE("Invalid recent project: path: " + path + " is not a directory or .code-workspace");
         return false;
      }
   }
   return true;
}


// A session could be writing this file while we read it so
// only removing it if it's in an invalid state for a few minutes.
void clearBadPwbProject(const core::FilePath& projFile)
{
   std::time_t lastWrite = projFile.getLastWriteTime();
   std::time_t now = std::time(nullptr);
   if ((now - lastWrite) > 120) // 2 minutes have passed
   {
      Error error = projFile.remove();
      if (error)
      {
         LOG_ERROR(error);
      }
      else
         LOG_DEBUG_MESSAGE("Removed invalid recent project file: " + projFile.getAbsolutePath());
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

void clearInvalidSessions()
{
   // We're going to give these sessions a minute or so before removing them in case they are just starting up
   LOCK_MUTEX(s_invalidSessionsMutex)
   {
      if (s_invalidSessions.size() > 0)
      {
         if (s_invalidSessionsTime + boost::posix_time::seconds(60) < boost::posix_time::microsec_clock::universal_time())
         {
            for (boost::shared_ptr<r_util::ActiveSession> session : s_invalidSessions)
            {
               if (!session->validate())
               {
                  Error error = session->destroy();
                  if (error)
                     LOG_ERROR(error);
                  else
                     LOG_DEBUG_MESSAGE("Destroyed invalid session in callback");
               }
               else
                  LOG_DEBUG_MESSAGE("Previously invalid session: " + session->id() + " is now valid");
            }
            s_invalidSessions.clear();
         }
      }
   }
   END_LOCK_MUTEX
}

std::vector<boost::shared_ptr<r_util::ActiveSession>> getActiveSessionList()
{
   std::unique_ptr<r_util::ActiveSessions> sessionsObj;
   std::vector<boost::shared_ptr<r_util::ActiveSession>> invalidSessions;
   std::vector<boost::shared_ptr<r_util::ActiveSession>> sessions;
   Error error = activeSessions(&sessionsObj);
   if (error)
      LOG_ERROR(error);
   else
   {
      sessions = sessionsObj->list(true, &invalidSessions);
      cullInvalidSessions(invalidSessions);
   }
   return sessions;
}

json::Array getActiveSessions(const std::string& hostPageUrl)
{
   system::User user;
   std::vector<boost::shared_ptr<r_util::ActiveSession>> invalidSessions;
   Error error = system::User::getCurrentUser(user);
   if (error)
   {
      LOG_ERROR(error);
      return json::Array();
   }

   json::Array result = session::workspaces::getActiveSessions(
            options().sessionUseFileStorage(),
            user,
            options().userScratchPath(),
            options().sharedStoragePath(),
            r_util::RpcActiveSessionsStorage::getDefaultRpcFunc(),
            session::filePathToProjectId(options().userScratchPath(), options().sharedStoragePath()),
            hostPageUrl,
            &invalidSessions);
   cullInvalidSessions(invalidSessions);

   // For non-launcher sessions, until rworkspaces receives job exit events, need to manually transition the state
   for (const json::Value& sessionValue : result)
   {
      json::Object sessionObj = sessionValue.getObject();
      auto it = sessionObj.find("activity_state");
      if (it != sessionObj.end())
      {
         std::string activityState = (*it).getValue().getString();
         if (activityState == "")
            sessionObj["activity_state"] = r_util::kActivityStateSuspended;
         else if (activityState == r_util::kActivityStateEnded)
            sessionObj["activity_state"] = r_util::kActivityStateFinished;
         else if (activityState == r_util::kActivityStateSaved)
            sessionObj["activity_state"] = r_util::kActivityStateSuspended;
      }
   }
   return result;
}

std::string getReliableActivityState(boost::shared_ptr<r_util::ActiveSession> pSession)
{
   std::string res = pSession->activityState();
   if (!res.empty())
      return res;

   // This session is an old one that's being migrated so just return empty so we reset it
   if (!pSession->hasProperty("editor"))
      return res;

   int retryCount = 5;
   do {
      LOG_DEBUG_MESSAGE("Found empty activity state for session: " + pSession->id() + "sleeping for 200 millis...");
      boost::this_thread::sleep(boost::posix_time::milliseconds(200));
      res = pSession->activityState();
      if (!res.empty())
         break;
   } while (--retryCount > 0);
   if (res.empty())
      LOG_WARNING_MESSAGE("Returning empty activity state for session: " + pSession->id());
   return res;
}

r_util::SessionScope getSessionScopeForSession(boost::shared_ptr<r_util::ActiveSession> pSession)
{
   std::string editor = pSession->editor();
   std::string sessionId = pSession->id();
   bool isRSession = editor == kWorkbenchRStudio;

   r_util::SessionScope scope;
   r_util::ProjectId projectId;

   if (isRSession)
   {
      projectId = session::projectToProjectId(options().userScratchPath(),
                                              options().sharedStoragePath(),
                                              pSession->project());
      scope = r_util::SessionScope::fromProjectId(projectId, sessionId);
   }
   else
   {
      scope = r_util::SessionScope::fromSessionId(sessionId, editor);
   }
   return scope;
}

/**
 * When using the job launcher, this method combined the ActiveSessions metadata with the
 * job status returned from the job launcher to produce the sessions JSON array that's
 * included in the model.
 */
json::Array getActiveLauncherSessions(const std::string &hostPageUrl, const json::Array& jobs)
{
   // enumerate active sessions
   using namespace core::r_util;
   core::json::Array sessionsJson;

   std::vector<boost::shared_ptr<ActiveSession>> sessions = getActiveSessionList();

   bool anyChanges = false;

   boost::posix_time::ptime sessionStatusTime = boost::posix_time::microsec_clock::universal_time();

   for (boost::shared_ptr<ActiveSession> pSession : sessions)
   {
      // create a scope for this session (need for the url)
      r_util::SessionScope scope = getSessionScopeForSession(pSession);

      std::string editor = pSession->editor();
      std::string sessionId = pSession->id();
      std::string project = pSession->project();
      bool isRSession = editor == kWorkbenchRStudio;

      ProjectId projectId = scope.projectId();

      // create session json
      core::json::Object sessionJson;

      std::string baseUrl = getSessionUrlForScope(scope, hostPageUrl);
      if (!project.empty() && (editor == kWorkbenchVSCode || editor == kWorkbenchPositron))
      {
         project = expandTilde(project);

         if (boost::algorithm::ends_with(project, ".code-workspace"))
            sessionJson["url"] = baseUrl + "?workspace=" + project;
         else
            sessionJson["url"] = baseUrl + "?folder=" + project;
      }
      else
         sessionJson["url"] = baseUrl;

      json::Object jobObj;
      std::string jobName;
      std::string jobWorkingDir = pSession->workingDir();
      std::string submissionTime;
      bool jobIsRunning = false;
      std::string statusDetail;

      // Get the activity state doing some retries in case it's being updated by the session
      std::string activityState = getReliableActivityState(pSession);

      // The user sent a request to quit/kill this session. We'll remove it once the job status says it's exited.
      bool destroyPending = activityState == kActivityStateDestroyPending;

      if (findJobForSessionId(jobs, pSession->id(), &jobObj))
      {
         std::string jobStatus;
         Error error = json::readObject(jobObj, "status", jobStatus);
         if (error)
         {
            LOG_ERROR(error);
            jobObj = json::Object();
         }
         else
         {
            bool stateChanged = updateActiveSessionFromJobStatus(*pSession, jobStatus, sessionId, jobObj, activityState, sessionStatusTime);
            anyChanges |= stateChanged;
            updateURLForNotebook(jobObj, scope, &sessionJson);

            if (stateChanged)
               activityState = getReliableActivityState(pSession);

            // This job launcher session was shutdown/killed previously and is now marked as exited in the job launcher
            // so remove the directory and don't include it in the returned metadata
            if (destroyPending && r_util::ActiveSession::isExitedState(activityState))
            {
               LOG_DEBUG_MESSAGE("Destroying launcher session in exited activityState: " + activityState);
               destroySession(pSession);
               continue;
            }
         }

         std::vector<std::string> tags;
         if (!getTagsFromJob(jobObj, &tags))
            continue;
         jobName = getJobNameFromJob(jobObj, tags);

         error = json::readObject(jobObj,
                                  "workingDirectory", jobWorkingDir,
                                  "submissionTime", submissionTime);
         if (error)
         {
            LOG_ERROR(error);
            continue;
         }
         jobIsRunning = jobStatus == "Running";

         error = json::getOptionalParam(jobObj, "statusMessage", std::string(),
                                        &statusDetail);
         if (error)
         {
            LOG_ERROR(error);
         }

         // Launcher jobs have no distinction between "running" and what
         // Workbench calls "starting" -- which is a transition period before
         // the session's port is known. So we create a synthetic status message
         // for this state.
         if (statusDetail.empty() && activityState == kActivityStateStarting)
         {
            statusDetail = "Waiting for the session to establish a network connection";
         }
      }
      // When only launcher jobs are enabled, don't expect the job for the session
      else if (options().launcherSessionsEnabled())
      {
         // This is to cover the remote possibility that the job launcher loses the job corresponding for a session the user
         // tried to destroy. In that event, we still want to destroy the session here.
         if (destroyPending)
         {
            LOG_DEBUG_MESSAGE("Clearing launcher session in destroy_pending state with no job present. The session may have been stopped by a shutdown event, or the user stopped the session but did not visit the homepage before the job expired.");
            destroySession(pSession);
            continue;
         }

         // Handle suspended R sessions that pre-date the addition of activityState, lastStateUpdated, and editor or marked themselves as suspending
         // when rworkspaces was not running and long enough ago that the job launcher removed the finished job.
         std::string curActivityState = activityState;
         if (curActivityState == kActivityStateSaved || curActivityState == kActivityStateSuspending || (pSession->lastStateUpdated() == 0.0 && curActivityState == ""))
         {
            LOG_DEBUG_MESSAGE("Updating R session with no job from activityState to 'suspended' from: " + curActivityState + " for: " + pSession->id());
            pSession->setActivityState(kActivityStateSuspended, true);
            activityState = kActivityStateSuspended;
            emitSessionExitedEvent(pSession->id(), pSession->editor(),
                                   kActivityStateSuspended,
                                   pSession->lastResumed(),
                                   pSession->suspensionTime());
         }
         // Either rworkspaces was not running when the job exited and now the job is gone
         // or the session started but the job launcher is slow to find the job (due to load balancing/polling)
         else if (curActivityState == kActivityStateRunning)
         {
            boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
            boost::posix_time::time_duration timeRunning = now - pSession->lastStateUpdatedTime();
            // give job launcher time to find the job in a clustered environment
            if (pSession->lastStateUpdated() != 0.0 && timeRunning.seconds() > 60)
            {
               LOG_DEBUG_MESSAGE("Updating running R session with no job after 60s from activityState 'running' to 'finished' for: " + pSession->id() + " session state updated: " + std::to_string(timeRunning.seconds()) + "s ago");
               pSession->setActivityState(kActivityStateFinished, true);
               activityState = kActivityStateFinished;
            }
            else
               LOG_DEBUG_MESSAGE("Not updating running R session's activity state with no job (< 60s): " + pSession->id() +
                                 " session state updated: " + std::to_string(timeRunning.seconds()) + "s ago");
         }
         else
            LOG_DEBUG_MESSAGE("Not updating R session with no job: " + editor + ":" + activityState + " lastStateUpdated: " + std::to_string(pSession->lastStateUpdated()));
      }

      sessionJson["id"] = sessionId;
      sessionJson["launch_parameters"] = pSession->launchParameters();
      sessionJson["created"] = pSession->created();
      sessionJson["activity_state"] = activityState;
      sessionJson["last_state_updated"] = pSession->lastStateUpdated();
      sessionJson["label"] = pSession->label();
      sessionJson["display_name"] = pSession->label();
      sessionJson["project"] = pSession->project();
      sessionJson["status_detail"] = statusDetail;
      sessionJson["last_used"] = pSession->lastUsed();
      sessionJson["r_version"] = pSession->rVersion();
      sessionJson["working_dir"] = pSession->workingDir();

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

         sessionJson["running"] = pSession->running();
         sessionJson["executing"] = pSession->executing();
         sessionJson["save_prompt_required"] = pSession->savePromptRequired();
         sessionJson["r_version_label"] = pSession->rVersionLabel();
         sessionJson["r_version_home"] = pSession->rVersionHome();
         sessionJson["suspend_size"] = static_cast<boost::int64_t>(
               pSession->running() ? 0 : pSession->suspendSize());
         sessionJson["workbench"] = kWorkbenchRStudio;
      }
      else
      {
         sessionJson["running"] = jobIsRunning;
         sessionJson["workbench"] = editor;
      }

      // add to sessions
      sessionsJson.push_back(sessionJson);
   }

   // Because this api is used to generate the model response, no need to trigger a session change event to trigger a model update
   // if (anyChanges)
   //   sessionEvents().onSessionChanged();

   // Now loop through the jobs and see if there are any that do not have ActiveSession metadata. This happens for
   // upgrade when there may be job launcher sessions and no active-sessions metadata.
   for (const json::Value& val : jobs)
   {
      if (!val.isObject())
         continue;

      const json::Object& jobObj = val.getObject();

      std::string sessionId, projectId;
      if (!getSessionIdFromJob(jobObj, sessionId, projectId))
         continue;

      bool found = false;
      for (boost::shared_ptr<ActiveSession> pSession : sessions)
      {
         if (pSession->id() == sessionId)
         {
            found = true;
            break;
         }
      }

      if (found)
         continue;

      std::string jobStatus;
      Error error = json::readObject(jobObj, "status", jobStatus);
      if (error)
      {
         LOG_ERROR(error);
         continue;
      }

      // Only creating model sessions from jobs that are active
      if (jobStatus != "Pending" && jobStatus != "Running")
         continue;

      ProjectId projectIdObj(projectId);
      SessionScope scope = SessionScope::fromProjectId(projectIdObj, sessionId);

      std::string workingDir, submissionTime;
      error = json::readObject(jobObj,
                               "workingDirectory", workingDir,
                               "submissionTime", submissionTime);
      if (error)
      {
         LOG_ERROR(error);
         continue;
      }

      std::vector<std::string> tags;
      if (!getTagsFromJob(jobObj, &tags))
         continue;

      std::string jobName = getJobNameFromJob(jobObj, tags);

      core::json::Object sessionJson;

      // create session json
      sessionJson["url"] = getSessionUrlForScope(scope, hostPageUrl);
      sessionJson["running"] = jobStatus == "Running";
      sessionJson["id"] = sessionId;

      sessionJson["working_dir"] = workingDir;
      sessionJson["created"] = submissionTime;
      sessionJson["workbench"] = scope.workbench();
      sessionJson["display_name"] = jobName;
      sessionJson["activity_state"] = jobStatus == "Pending" ? r_util::kActivityStatePending : r_util::kActivityStateRunning;
      sessionJson["last_state_updated"] = submissionTime; // Is there anything more accurate?

      updateURLForNotebook(jobObj, scope, &sessionJson);

      LOG_DEBUG_MESSAGE("No session metadata for running job: " + sessionId + " status: " + jobStatus + " " + scope.workbench());

      sessionsJson.push_back(sessionJson);
   }
   return sessionsJson;
}

Error getActiveSessionObjects(const std::string& username, std::vector<SessionInfo>& outSessions)
{
   std::unique_ptr<r_util::ActiveSessions> sessionsObj;
   Error error = activeSessions(&sessionsObj);
   if (error)
      return error;

   std::vector<boost::shared_ptr<r_util::ActiveSession> > sessions = getActiveSessionList();

   BOOST_FOREACH(const boost::shared_ptr<r_util::ActiveSession>& session, sessions)
   {
      SessionInfo sessionInfo;
      sessionInfo.session = session;

      // get the project id for the session
      r_util::ProjectId projectId = session::projectToProjectId(options().userScratchPath(),
                                                        options().sharedStoragePath(),
                                                        session->project());

      if (session->editor() == kWorkbenchRStudio)
      {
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
      }

      outSessions.push_back(sessionInfo);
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
   SessionOperationType opType,
   const std::string& oldActivityState)
{
   // allow Ok and Not Found responses
   // Not Found indicates the Job does not exist
   // in this case, we'd still want to clean up the session on disk
   if (response.statusCode() != http::status::Ok &&
       response.statusCode() != http::status::NotFound)
   {
      LOG_ERROR_MESSAGE("Session operation failed with status code: " + std::to_string(response.statusCode()));
      if (sessionInfo)
      {
         if (!oldActivityState.empty())
         {
            LOG_DEBUG_MESSAGE("Restoring session to old activity state: " + oldActivityState);
            sessionInfo->session->setActivityState(oldActivityState, false);
            sessionEvents().onSessionChanged();
         }
      }
      return;
   }

   if (opType != Shutdown && opType != Kill)
      return;

   // Session successfully stopped - mark the activeSession to be removed when the job status reports as finished
   // there might be some time after this call that the job is still reported as 'running' so this keeps the job launcher
   // status as the final source of truth and doesn't remove the session from the homepage too early.
   if (sessionInfo)
   {
      LOG_DEBUG_MESSAGE("Launcher session with activityState: " + sessionInfo->session->activityState() + " transitioning to destroy_pending for: " + sessionInfo->session->id());
      sessionInfo->session->setActivityState(r_util::kActivityStateDestroyPending, false);
   }
}

void handleSessionRpcError(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   const std::string& opName,
   const std::string& sessionId,
   const std::string& oldActivityState,
   const Error& error)
{
   Error newError = error;
   newError.addProperty("operation", opName);

   if (!oldActivityState.empty())
   {
      std::unique_ptr<r_util::ActiveSessions> sessions;
      Error error = activeSessions(&sessions);
      if (error)
         LOG_ERROR(error);
      else
      {
         boost::shared_ptr<r_util::ActiveSession> pSession = sessions->get(sessionId);
         if (pSession && !pSession->emptySession())
         {
            LOG_DEBUG_MESSAGE("Session RPC " + opName + " failed - restoring activityState to: " + oldActivityState);
            pSession->setActivityState(oldActivityState, false);
            sessionEvents().onSessionChanged();
         }
         else
            LOG_DEBUG_MESSAGE("Session RPC " + opName + " failed - no session found to restore activityState to: " + oldActivityState);
      }
   }

   // simply log the error if we couldn't abort the session
   // this will not make it back to the UI since this call
   // was fire-and-forget
   LOG_ERROR(newError);
}

Error doLauncherSessionOperation(const std::string& sessionId,
                                 const SessionInfo* pInfoPtr,
                                 SessionOperationType opType,
                                 const std::string& username,
                                 boost::shared_ptr<core::http::AsyncConnection> pConnection,
                                 bool* pAnySessionChanges)
{
   std::string curActivityState;
   *pAnySessionChanges = false;

   if (opType == Shutdown)
   {
      json::Array params;
      params.push_back(json::Value(sessionId));
      params.push_back(json::Value(username));

      // send kill method
      boost::shared_ptr<SessionInfo> state;
      if (pInfoPtr)
      {
         state.reset(new SessionInfo(*pInfoPtr));
         if (!r_util::ActiveSession::isExitedState(pInfoPtr->session->activityState()))
         {
            curActivityState = pInfoPtr->session->activityState();
            LOG_DEBUG_MESSAGE("Session activityState changed to shutting_down from: " + curActivityState + " for session: " + sessionId);
            pInfoPtr->session->setActivityState(r_util::kActivityStateShuttingDown, true);
            *pAnySessionChanges = true;
         }
         else
            LOG_DEBUG_MESSAGE("Shutting down session while already in state: " + pInfoPtr->session->activityState());

      }

      server_core::sessions::sendMethodToLocalServer(
               pConnection->ioContext(),
               "job_launcher_rpc/shutdown_session",
               params,
               options().rpcSharedSecret(),
               boost::bind(handleLauncherSessionRpcResponse, pConnection, _1, state, opType, curActivityState),
               boost::bind(handleSessionRpcError, pConnection, "shutdown", sessionId, curActivityState, _1));
   }
   else if (opType == Kill)
   {
      json::Array params;
      params.push_back(json::Value(sessionId));
      params.push_back(json::Value(username));

      // send kill method
      boost::shared_ptr<SessionInfo> state;
      if (pInfoPtr)
      {
         state.reset(new SessionInfo(*pInfoPtr));
         if (!r_util::ActiveSession::isExitedState(pInfoPtr->session->activityState()))
         {
            curActivityState = pInfoPtr->session->activityState();
            LOG_DEBUG_MESSAGE("Session activityState changed to quitting from: " + curActivityState + " for kill of session: " + sessionId);
            pInfoPtr->session->setActivityState(r_util::kActivityStateQuitting, true);
            *pAnySessionChanges = true;
         }
         else
            LOG_DEBUG_MESSAGE("Quitting while already in state: " + pInfoPtr->session->activityState());
      }

      server_core::sessions::sendMethodToLocalServer(
               pConnection->ioContext(),
               "job_launcher_rpc/kill_session",
               params,
               options().rpcSharedSecret(),
               boost::bind(handleLauncherSessionRpcResponse, pConnection, _1, state, opType, curActivityState),
               boost::bind(handleSessionRpcError, pConnection, "kill", sessionId, curActivityState, _1));
   }
   else if (opType == Suspend)
   {
      json::Array params;
      params.push_back(json::Value(true));

      // send suspend method
      boost::shared_ptr<SessionInfo> state;
      bool wrongState = false;
      if (pInfoPtr)
      {

         state.reset(new SessionInfo(*pInfoPtr));
         if (!r_util::ActiveSession::isSessionEndedState(pInfoPtr->session->activityState()))
         {
            curActivityState = pInfoPtr->session->activityState();
            LOG_DEBUG_MESSAGE("Session activityState changed to suspending from: " + curActivityState + " for session: " + sessionId);
            pInfoPtr->session->setActivityState(r_util::kActivityStateSuspending, true);
            *pAnySessionChanges = true;
         }
         else
         {
            LOG_DEBUG_MESSAGE("Suspending while already in state: " + pInfoPtr->session->activityState());
            wrongState = true;
         }
      }

      if (!wrongState)
         server_core::sessions::sendMethodToLauncherSession(
                  pConnection->ioContext(),
                  sessionId,
                  username,
                  "suspend_session",
                  params,
                  options().rpcSharedSecret(),
                  boost::bind(handleLauncherSessionRpcResponse, pConnection, _1, state, opType, curActivityState),
                  boost::bind(handleSessionRpcError, pConnection, "suspend", sessionId, curActivityState, _1));
   }

   return Success();
}

Error doSessionOperation(const std::string& sessionId,
                         const SessionInfo* pInfoPtr,
                         SessionOperationType opType,
                         const std::string& username,
                         boost::shared_ptr<core::http::AsyncConnection> pConnection,
                         bool* pAnySessionChanges)
{
   // attempt to find the session's pid
   pid_t pid = -1;
   if (!pInfoPtr)
      pid = server_core::sessions::findSessionPid(sessionId, username);
   else if (pInfoPtr->pid)
      pid = pInfoPtr->pid.get();

   std::string curActivityState;

   if (pInfoPtr)
      curActivityState = pInfoPtr->session->activityState();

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
         {
            state.reset(new SessionInfo(*pInfoPtr));
            LOG_DEBUG_MESSAGE("Session activityState changed to shutting_down from: " + pInfoPtr->session->activityState() + " for session: " + sessionId);
            pInfoPtr->session->setActivityState(r_util::kActivityStateShuttingDown, true);
            *pAnySessionChanges = true;
         }

         server_core::sessions::sendMethodToSession(
                  pConnection->ioContext(),
                  username,
                  "abort",
                  params,
                  pid,
                  boost::bind(handleSessionRpcResponse, pConnection, _1, pid, state, opType),
                  boost::bind(handleSessionRpcError, pConnection, "shutdown", sessionId, curActivityState, _1));
      }
      else if (opType == Kill)
      {
         if (pInfoPtr)
         {
            LOG_DEBUG_MESSAGE("Session activityState changed to quitting from: " + pInfoPtr->session->activityState() + " for kill of session: " + sessionId);
            pInfoPtr->session->setActivityState(r_util::kActivityStateQuitting, true);
            *pAnySessionChanges = true;
         }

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
         bool wrongState = false;
         if (pInfoPtr)
         {
            if (!r_util::ActiveSession::isSessionEndedState(pInfoPtr->session->activityState()))
            {
               state.reset(new SessionInfo(*pInfoPtr));
               LOG_DEBUG_MESSAGE("Session activityState changed to suspending from: " + pInfoPtr->session->activityState() + " for session: " + sessionId);
               pInfoPtr->session->setActivityState(r_util::kActivityStateSuspending, true);
               *pAnySessionChanges = true;
            }
            else
               wrongState = true;
         }

         if (!wrongState)
            server_core::sessions::sendMethodToSession(
                     pConnection->ioContext(),
                     username,
                     "suspend_session",
                     params,
                     pid,
                     boost::bind(handleSessionRpcResponse, pConnection, _1, pid, state, opType),
                     boost::bind(handleSessionRpcError, pConnection, "suspend", sessionId, curActivityState, _1));
      }
   }
   else if (pInfoPtr)
   {
      if (opType == Kill || opType == Shutdown)
      {
         if (!r_util::ActiveSession::isExitedState(pInfoPtr->session->activityState()))
         {
            LOG_DEBUG_MESSAGE("Session has already exited - updating activityState from: " + pInfoPtr->session->activityState() + " to finished");
            pInfoPtr->session->setActivityState(r_util::kActivityStateFinished, true);
            sessionEvents().onSessionChanged();
            *pAnySessionChanges = true;
         }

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

   bool anySessionChanges = false;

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
      error = opFunc(sessionId, currentInfoPtr, opType, systemUsername, pConnection, &anySessionChanges);
      if (error)
         LOG_ERROR(error);
   }

   if (anySessionChanges)
      sessionEvents().onSessionChanged();

   return Success();
}

Error createNewSession(const std::string& hostPageUrl,
                       const std::string& projectId,
                       const std::string& workingDir,
                       const json::Value& launchParams,
                       const std::string& workbench,
                       const std::string& path,
                       const std::string& name,
                       const std::string& workspace,
                       std::string* pNewSessionUrl,
                       std::string* pNewSessionId,
                       std::string* pNewProjectId)
{
   std::string sessionId;
   using namespace r_util;

   SessionScope scope;

   bool isJupyter = false;
   std::string vscodeQuery;

   std::unique_ptr<ActiveSessions> sessions;
   Error error = activeSessions(&sessions);
   if (error)
      return error;

   if (workbench == kWorkbenchJupyterLab ||
       workbench == kWorkbenchJupyterNotebook ||
       workbench == kWorkbenchVSCode ||
       workbench == kWorkbenchPositron)
   {
      std::string projectPath;
      if (workbench == kWorkbenchVSCode || workbench == kWorkbenchPositron)
      {
         if (!workspace.empty())
         {
           vscodeQuery = "workspace=" + expandTilde(workspace);
           projectPath = workspace;
         }
         else if (!workingDir.empty() && workingDir != "~")
         {
           vscodeQuery = "folder=" + expandTilde(workingDir);
           projectPath = workingDir;
         }
      }

      // Storing active session for all types of sessions so we can track the status, name, etc. outside of the job launcher info
      Error error = sessions->create(projectPath, workingDir, launchParams, true, workbench, &sessionId);
      if (error)
         return error;

      if (workbench == kWorkbenchJupyterLab)
      {
         // jupyter sessions do not store metadata on disk
         // so we do not need to create an ActiveSession object
         scope = r_util::SessionScope::jupyterLabSession(sessionId);
         isJupyter = true;
      }
      else if (workbench == kWorkbenchJupyterNotebook)
      {
         scope = r_util::SessionScope::jupyterNotebookSession(sessionId);
         isJupyter = true;
      }
      else if (workbench == kWorkbenchVSCode)
      {
         scope = r_util::SessionScope::vscodeSession(sessionId);
         FilePath settingsTemplate = getSettingsFileFromProfileDirOrXdg(
                                         options().vscodeProfileDir(),
                                         "vscode-user-settings.json");
         copyCodeServerUserSettingsTemplate("VS Code user settings",
                                            settingsTemplate.getAbsolutePath(),
                                            options().vscodeUserDataDir());
      }
      else if (workbench == kWorkbenchPositron)
      {
         scope = r_util::SessionScope::positronSession(sessionId);
         FilePath settingsTemplate = getSettingsFileFromProfileDirOrXdg(
                                         options().positronProfileDir(),
                                         "positron-user-settings.json");
         copyCodeServerUserSettingsTemplate("Positron user settings",
                                            settingsTemplate.getAbsolutePath(),
                                            options().positronUserDataDir());
      }
   }
   else if (workbench == kWorkbenchRStudio)
   {
      // allocate a new session
      // use the working dir as the project directory by default
      // use the special project "none" for the special empty project.
      std::string workingDirectory = workingDir;
      std::string project = projectId.empty() || projectId == kProjectNoneId ? kProjectNone : workingDirectory;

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

      LOG_DEBUG_MESSAGE("Creating RStudio sessions/active directory with specified project id: " + projectId + " project: " + project + " working dir: " + workingDirectory);

      if (workingDirectory.empty())
      {
          if (!projectId.empty())
          {
             std::string projectPath = session::projectIdToProject(options().userScratchPath(), options().sharedStoragePath(), projectId);
             if (projectPath != kProjectNone)
             {
                workingDirectory = projectPath;
                project = workingDirectory;
             }
             else
                workingDirectory = "~";

             LOG_DEBUG_MESSAGE("Mapped projectId to projectPath: " + projectPath + " with workingDir: " + workingDirectory);
          }
          else
             workingDirectory = "~";
      }
      FilePath workingDirFilePath(expandTilde(workingDirectory));
      std::string useProjectId = projectId;
      if (!workingDirFilePath.exists())
      {
         LOG_ERROR_MESSAGE("New session working directory does not exist: " + workingDirFilePath.getAbsolutePath());
         return Error(boost::system::errc::invalid_argument, "Invalid working directory: " + workingDirFilePath.getAbsolutePath(), ERROR_LOCATION);
      }
      // If the api did not specify the projectId and did specify a working directory that's not ~, see if we have a project_id for that working directory
      // and use it as the project_id for the session.
      else if (projectId.empty())
      {
         if (!workingDir.empty())
         {
            std::string foundProjectId = session::lookupProjectId(workingDirectory, options().userScratchPath(), options().sharedStoragePath());
            if (!foundProjectId.empty())
            {
               if (!r_util::projectFromDirectory(workingDirFilePath).isEmpty())
               {
                  LOG_DEBUG_MESSAGE("Found projectId: " + foundProjectId + " for: " + workingDirectory + " for new session");
                  useProjectId = foundProjectId;
                  project = workingDirectory;
               }
               else
               {
                  LOG_DEBUG_MESSAGE("Found projectId: " + foundProjectId + " but: " + workingDirectory + " in not an RStudio project");
                  useProjectId = kProjectNoneId;
               }
            }
            else
            {
               LOG_DEBUG_MESSAGE("No projectId: for: " + workingDirectory + " for new session");
               useProjectId = kProjectNoneId;
            }
         }
         else {
            LOG_DEBUG_MESSAGE("No projectId and no workingDir specified for new session");
            useProjectId = kProjectNoneId;
         }
      }
      else
         useProjectId = projectId;


      // allocate a new session for the project
      Error error = sessions->create(project, workingDirectory, launchParams, true, kWorkbenchRStudio, &sessionId);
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
            *pNewProjectId = useProjectId;

         scope = r_util::SessionScope::fromProjectId(ProjectId(useProjectId), sessionId);
      }
   }
   else
   {
      return Error(boost::system::errc::invalid_argument, "Invalid workbench type: " + workbench, ERROR_LOCATION);
   }

   // If no hostPageUrl is provided, will return /s/<session-id> to let the caller add it
   // For the homepage, the code uses the referer header that takes away the workspaces scope
   // and adds the session scope returning the complete url.
    *pNewSessionUrl = getSessionUrlForScope(scope, hostPageUrl);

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

   if (!vscodeQuery.empty())
      *pNewSessionUrl += "?" + vscodeQuery;

   // optionally return the id
   if (pNewSessionId != nullptr)
   {
      *pNewSessionId = sessionId;
   }

   return Success();
}

Error updateSessionLaunchParams(const std::string& sessionId,
                                const core::json::Value& launchParams,
                                std::string* pSessionUrl, std::string* pProjectId)
{
   using namespace r_util;

   std::unique_ptr<ActiveSessions> sessions;
   Error error = activeSessions(&sessions);
   if (error)
      return error;

   boost::shared_ptr<ActiveSession> pSession = sessions->get(sessionId);

   if (launchParams.isObject())
   {
      pSession->setLaunchParameters(launchParams);
   }

   // Updating the state to 'resuming' as this call will be immediately followed by
   // a launch_session request for a suspended session
   pSession->setActivityState(kActivityStateResuming, true);

   SessionScope scope = getSessionScopeForSession(pSession);
   *pSessionUrl = getSessionUrlForScope(scope, "");
   *pProjectId = scope.projectId().asString();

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

/*
 * When there's an RStudio project for the same folder, the VS Code extension creates its file with the same
 * project id. This code merges the VS Code, Positron project description (toAdd) into the current RStudio project curProj.
 */
void mergeProjects(core::json::Object& curProj, double curLastUsed, const core::json::Object& toAdd, double toAddLastUsed)
{
   if (curLastUsed < toAddLastUsed)
   {
      curProj["last_used"] = static_cast<long>(toAddLastUsed);
      std::string toAddLastEditor;
      Error error = getOptionalParam(toAdd, "last_editor", std::string(), &toAddLastEditor);
      if (!error && !toAddLastEditor.empty())
         curProj["last_editor"] = toAddLastEditor;
   }

   // Merge the editors arrays
   json::Array toAddEditorsJson, curEditorsJson;
   Error error = getOptionalParam(toAdd, "editors", json::Array(), &toAddEditorsJson);
   if (!error)
   {
      std::vector<std::string> newEditors, curEditors;

      error = getOptionalParam(curProj, "editors", json::Array(), &curEditorsJson);
      if (!error)
      {
         for (const json::Value& curEditorJson : curEditorsJson)
         {
            if (!curEditorJson.isString())
               continue;

            std::string curEditor = curEditorJson.getString();
            curEditors.push_back(curEditor);
         }

         for (const json::Value& toAddEditorJson : toAddEditorsJson)
         {
            if (!toAddEditorJson.isString())
               continue;

            bool found = false;
            std::string toAddEditor = toAddEditorJson.getString();
            for (const std::string& curEditor : curEditors)
            {
               if (curEditor == toAddEditor)
               {
                  found = true;
                  break;
               }
            }
            if (!found)
               newEditors.push_back(toAddEditor);
         }
         if (newEditors.size() > 0)
         {
            if (curLastUsed < toAddLastUsed)
            {
               for (std::string curEditor : curEditors)
                  toAddEditorsJson.push_back(curEditor);
               curProj["editors"] = toAddEditorsJson;
            }
            else
            {
               for (std::string newEditor : newEditors)
                  curEditorsJson.push_back(newEditor);
               curProj["editors"] = curEditorsJson;
            }
         }
      }
   }

   // Pick the older created time between the two
   double curProjCreated, toAddCreated;
   error = getOptionalParam(toAdd, "created", 0.0, &toAddCreated);
   if (!error && toAddCreated != 0.0)
   {
      error = getOptionalParam(curProj, "created", 0.0, &curProjCreated);
      if (!error && curProjCreated > toAddCreated)
         curProj["created"] = toAddCreated;
   }

   // Merge R and Python versions
   std::string curRVersion, curPyVersion, addRVersion, addPyVersion;
   error = getOptionalParam(curProj, "last_r_version", std::string(), &curRVersion);
   if (error)
      curRVersion = std::string();
   error = getOptionalParam(toAdd, "last_r_version", std::string(), &addRVersion);
   if (error)
      addRVersion = std::string();
   if (!addRVersion.empty())
   {
      if (curRVersion.empty() || curLastUsed < toAddLastUsed)
         curProj["last_r_version"] = addRVersion;
   }

   error = getOptionalParam(curProj, "last_python_version", std::string(), &curPyVersion);
   if (error)
      curPyVersion = std::string();
   error = getOptionalParam(toAdd, "last_python_version", std::string(), &addPyVersion);
   if (error)
      addPyVersion = std::string();
   if (!addPyVersion.empty())
   {
      if (curPyVersion.empty() || curLastUsed < toAddLastUsed)
         curProj["last_python_version"] = addPyVersion;
   }
}

void insertOrUpdateRecentProject(const core::json::Object& toAdd, std::vector<json::Object>* pRecentProjects)
{
   double toAddLastUsed;
   bool inserted = false;
   bool missingDate = false;
   std::string toAddId;
   Error error = json::getOptionalParam(toAdd, "id", std::string(), &toAddId);
   if (error || toAddId.empty())
   {
      LOG_ERROR_MESSAGE("Skipping recent project missing an id");
      return;
   }

   if (!json::readObject(toAdd, "last_used", toAddLastUsed))
   {
      for (auto it = pRecentProjects->begin(); it != pRecentProjects->end(); ++it)
      {
         if (!it->isObject())
            continue;

         json::Object curProj = it->getObject();
         double curLastUsed;
         error = json::readObject(curProj, "last_used", curLastUsed);
         if (!error)
         {
            std::string curId;
            error = json::getOptionalParam(curProj, "id", std::string(), &curId);
            if (!error && curId == toAddId)
            {
               mergeProjects(curProj, curLastUsed, toAdd, toAddLastUsed);
               inserted = true;
               break;
            }
         }
         else
         {
            missingDate = true;
         }
      }
   }
   else
      missingDate = true;

   if (missingDate)
      LOG_WARNING_MESSAGE("Recent projects - missing last_used in a project");

   if (!inserted)
      pRecentProjects->push_back(toAdd);
}

Error addPwbRecentProjects(core::json::Array* pRecentProjects)
{
   core::FilePath userScratchPath = options().userScratchPath();
   core::FilePath recentProjDir = options().pwbUserDataDir().completePath("recent_projects");

   std::vector<core::FilePath> projFiles;

   Error error = recentProjDir.getChildren(projFiles);
   if (error)
      return error;

   std::vector<json::Object> newProjects;

   for (core::FilePath projFile : projFiles)
   {
      if (projFile.getExtension() != ".json")
         continue;

      std::string jsonStr;
      Error error = core::readStringFromFile(projFile, &jsonStr);
      if (error)
      {
         LOG_DEBUG_MESSAGE("Error reading recent project metadata file: " +
                           projFile.getAbsolutePath() + ": " + error.getSummary());
         clearBadPwbProject(projFile);
         continue;
      }

      core::json::Object projMetadata;

      error = projMetadata.parse(jsonStr);
      if (error)
      {
         LOG_DEBUG_MESSAGE("Error parsing recent project metadata file: " +
                           projFile.getAbsolutePath() + ": " + error.getSummary());
         clearBadPwbProject(projFile);
         continue;
      }
      if (!validPwbProject(projMetadata))
      {
         clearBadPwbProject(projFile);
         continue;
      }

      r_util::ProjectId projectId(projMetadata["id"].getString());
      if (isProjectClosed(userScratchPath, projectId))
      {
         continue;
      }

      newProjects.push_back(projMetadata);
   }

   // Sort by last-used. Unfortunately json::Array does not support insert so
   // need to use a temporary vector to do the sorting.
   if (newProjects.size() > 0)
   {
      std::vector<json::Object> allProjects;
      for (const json::Value& oldProj : *pRecentProjects)
      {
         if (oldProj.isObject())
            allProjects.push_back(oldProj.getObject());
      }

      for (const json::Object& newProj : newProjects)
         insertOrUpdateRecentProject(newProj, &allProjects);

      (*pRecentProjects).clear();

      for (const json::Object& proj : allProjects)
         (*pRecentProjects).push_back(proj);
   }
   return Success();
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
      Error error =  activeSessionsDir(&activeSessionsDir_);
      if (error)
         LOG_ERROR(error);

      recentProjectsDir_ = recentProjectsDir();
      pwbRecentProjectsDir_ = pwbRecentProjectsDir();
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
               LOG_DEBUG_MESSAGE("Active sessions main dir changed path: " + filePath.getAbsolutePath());
               changeTypes.push_back(ChangeTypeSessions);
            }
            else if (filePath.getFilename() == "running"   ||
                     filePath.getFilename() == "executing" ||
                     filePath.getFilename() == "last-used")
            {
               LOG_DEBUG_MESSAGE("Detected session status change for: " + filePath.getFilename() + " file change");
               changeTypes.push_back(ChangeTypeSessionStatus);
            }
            else if (filePath.getFilename() == "activity_state")
            {
               std::string curState = core::file_utils::readFile(filePath);
               // These are the states that the session can set that the user cares about.
               // 'Running' and 'ShuttingDown' can also be set by rworkspaces, and in that case this update has already been processed.
               // so this likely causes an extra model refresh in those cases.
               if (curState == r_util::kActivityStateResuming || curState == r_util::kActivityStateRunning ||
                   curState == r_util::kActivityStateShuttingDown || curState == r_util::kActivityStateDestroyPending)
               {
                  LOG_DEBUG_MESSAGE("New activityState from file change: " + curState + " for: " + filePath.getFilename());
                  changeTypes.push_back(ChangeTypeSessionStatus);
               }
               else
                  LOG_DEBUG_MESSAGE("Ignoring activityState file change with state: " + curState);
            }
            else
               LOG_DEBUG_MESSAGE("Active sessions file changed ignored for: " + filePath.getFilename());
         }
         else if (filePath.isWithin(recentProjectsDir_) || filePath.isWithin(pwbRecentProjectsDir_))
         {
            LOG_DEBUG_MESSAGE("Recent projects dir changed: " + filePath.getAbsolutePath());
            changeTypes.push_back(ChangeTypeRecentProjects);
         }
         else if (filePath.isWithin(userSettingsDir_))
         {
            LOG_DEBUG_MESSAGE("User settings dir changed: " + filePath.getAbsolutePath());
            changeTypes.push_back(ChangeTypeUserSettings);
         }
         else if (filePath.isWithin(sharedProjectsDir_))
         {
            LOG_DEBUG_MESSAGE("Shared projects dir changed: " + filePath.getAbsolutePath());
            changeTypes.push_back(ChangeTypeSharedProjects);
         }
         else if (filePath.isWithin(recentlyPublishedDir_))
         {
            LOG_DEBUG_MESSAGE("Recently published dir changed: " + filePath.getAbsolutePath());
            changeTypes.push_back(ChangeTypeRecentlyPublished);
         }
         else
         {
            LOG_WARNING_MESSAGE("Unexpected path for workspaces file monitor: "
                                + filePath.getAbsolutePath());
         }
      }
      if (changeTypes.size() > 0)
      {
         LOG_DEBUG_MESSAGE("Calling file changed handler with: " + std::to_string(changeTypes.size()) + " change types");
         onChanges(changeTypes);
      }
      else
         LOG_DEBUG_MESSAGE("No detected model changes from file change event");
   }

private:
   FilePath activeSessionsDir_;
   FilePath recentProjectsDir_;
   FilePath pwbRecentProjectsDir_;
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

  LOG_DEBUG_MESSAGE("Monitor file system changes for path: " + filePath.getAbsolutePath());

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

   FilePath activeSessionsPath;
   Error error = activeSessionsDir(&activeSessionsPath);
   if (error)
      LOG_ERROR(error);

   // register monitoring
   registerFileMonitor(activeSessionsPath, true, cb);
   registerFileMonitor(recentProjectsDir(), false, cb);
   registerFileMonitor(userSettingsDir(), false, cb);
   registerFileMonitor(sharedProjectsDir(), false, cb);
   registerFileMonitor(recentlyPublishedDir(), false, cb);
   registerFileMonitor(pwbRecentProjectsDir(), false, cb);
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

SessionEvents& sessionEvents()
{
   static SessionEvents instance;
   return instance;
}

void updateSessionForStatusChange(server_core::sessions::SessionStatusEvent& statusEvent)
{
   using namespace core::r_util;
   using namespace server_core::sessions;

   if (statusEvent.sessionId == kWorkspacesId)
   {
      // If we try to look up the workspaces id as a session, it can create that directory that leads to weirdness
      LOG_DEBUG_MESSAGE("Ignoring session status event for workspaces process");
      return;
   }

   std::unique_ptr<ActiveSessions> sessions;
   Error error = activeSessions(&sessions);
   if (error)
   {
      LOG_ERROR_MESSAGE("Unable to update session for status change because ActiveSessions could not be retrieved.");
      LOG_ERROR(error);
      return;
   }


   boost::shared_ptr<ActiveSession> pSession = sessions->get(statusEvent.sessionId);
   if (pSession && !pSession->emptySession())
   {
      std::string oldState = pSession->activityState();
      std::string sessionStatus = statusEvent.status;
      if (sessionStatus == SessionStatusEvent::Status::Starting)
      {
         // Session might have marked itself as running before we get this event
         if (oldState != kActivityStateRunning)
            updateActivityStateFromSessionStatus(*pSession, oldState, kActivityStateStarting, sessionStatus, true);
      }
      else if (sessionStatus == SessionStatusEvent::Status::Finished)
      {
         std::string newState;
         if (!r_util::ActiveSession::isExitedState(oldState))
         {
            if (oldState == kActivityStateSaved || oldState == kActivityStateSuspending || oldState == kActivityStateSuspended)
               newState = kActivityStateSuspended;
            else
               newState = isRSessionSuccessCode(statusEvent.exitCode) ? kActivityStateFinished : kActivityStateFailed;

            updateActivityStateFromSessionStatus(*pSession, oldState, newState, sessionStatus, true);
         }
      }
      else
         LOG_DEBUG_MESSAGE("Unrecognized session status in event: " + sessionStatus + " for session: " + pSession->id());
   }
   else
   {
      LOG_DEBUG_MESSAGE("Received session status event but no active session with id: " + statusEvent.sessionId + " - status: " + statusEvent.status);
   }
}

// Called by rserver when getSessionEndpoints has finished
void applySessionStatusUpdate(server_core::sessions::SessionStatusUpdate& statusUpdate)
{
   using namespace core::r_util;
   using namespace server_core::sessions;

   int numRemoved = s_initInProgressSessions.erase(statusUpdate.sessionId);

   if (numRemoved == 0)
      LOG_WARNING_MESSAGE("No elements removed in statusUpdate: " + statusUpdate.toJson().writeFormatted() +
                          " numInProgress: " + std::to_string(s_initInProgressSessions.size()));
   else
      LOG_DEBUG_MESSAGE("In sessionStatusUpdate: " + statusUpdate.toJson().writeFormatted() +
                        " numInProgress: " + std::to_string(s_initInProgressSessions.size()));

   std::unique_ptr<ActiveSessions> sessions;
   Error error = activeSessions(&sessions);
   if (error)
   {
      LOG_ERROR_MESSAGE("Unable to update session status because ActiveSessions could not be retrieved.");
      LOG_ERROR(error);
      return;
   }

   boost::shared_ptr<ActiveSession> pSession = sessions->get(statusUpdate.sessionId);
   if (pSession && !pSession->emptySession())
   {
      std::string oldState = pSession->activityState();
      std::string sessionStatus = statusUpdate.status;

      LOG_DEBUG_MESSAGE("Updating session status with old: " + oldState + " and new: " + sessionStatus);

      if (sessionStatus == server_core::sessions::SessionStatusUpdate::Status::Running)
      {
         // Session might have marked itself as running before we get this event or be in the midst of exiting/suspending so ignore those transitions
         if (oldState != kActivityStateRunning && !r_util::ActiveSession::isSessionEndedState(oldState) && oldState != kActivityStateSuspending)
         {
            LOG_DEBUG_MESSAGE("Updating activity state to running");
            updateActivityStateFromSessionStatus(*pSession, oldState, kActivityStateRunning, sessionStatus, true);
         }
         // The session may have updated the activtyState file to running but the file monitor has not refreshed it yet
         // so its better to refresh here since it's a one-time event than miss
         else if (oldState == kActivityStateRunning)
         {
            LOG_DEBUG_MESSAGE("Refresh model from session status event even though session is already running");
            sessionEvents().onSessionChanged();
         }
         else
            LOG_DEBUG_MESSAGE("Ignoring session status update to 'running' when in: " + oldState);
      }
      else if (sessionStatus == server_core::sessions::SessionStatusUpdate::Status::Failed)
      {
         std::string newState;
         if (!r_util::ActiveSession::isExitedState(oldState) && oldState != kActivityStateDestroyPending)
         {
            LOG_DEBUG_MESSAGE("Updating activityState to 'failed' from session status update when in: " + oldState);
            newState = kActivityStateFailed;
            updateActivityStateFromSessionStatus(*pSession, oldState, newState, sessionStatus, true);
         }
         else
            LOG_DEBUG_MESSAGE("Ignoring session status update to 'failed' when in: " + oldState);
      }
      else if (sessionStatus == server_core::sessions::SessionStatusUpdate::Status::NoJobForSession)
         LOG_DEBUG_MESSAGE("InitSession - no job found for session");
      else if (sessionStatus == server_core::sessions::SessionStatusUpdate::Status::RequestError)
         LOG_ERROR_MESSAGE("InitSession - server received error from job launcher to retrieve endpoints");
      else
         LOG_DEBUG_MESSAGE("Unrecognized session status update: " + sessionStatus + " for session: " + pSession->id());
   }
   else
   {
      LOG_DEBUG_MESSAGE("Received session status update but found no active session with id: " + statusUpdate.sessionId + " - status: " + statusUpdate.status);
   }
}


} // namespace api
} // namespace workspaces
} // namespace session
} // namespace rstudio
