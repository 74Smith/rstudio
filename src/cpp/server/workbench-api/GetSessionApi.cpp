/*
 * GetSessionApi.cpp
 *
 * Copyright (C) 2024 by Posit, PBC
 *
 * Unless you have received this program directly from Posit pursuant
 * to the terms of a commercial license agreement with Posit, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "GetSessionApi.hpp"
#include "WorkbenchApi.hpp"

#include <boost/regex.hpp>
#include <boost/asio/system_timer.hpp>

#include <core/r_util/RSessionContext.hpp>
#include <core/system/User.hpp>

#include <server/auth/api/AuthToken.hpp>
#include <server/auth/api/AuthTokenStore.hpp>

#include <server/DBSessionStoragePolicy.hpp>

#include <session/SessionWorkspaces.hpp>

#include <server/positron/PositronOptions.hpp>
#include <server/vscode/VSCodeOptions.hpp>
#include <server/jupyter/JupyterOptions.hpp>
#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include "../job_launcher/Job.hpp"
#include "../ServerUserProfiles.hpp"
#include "../ServerJobLauncher.hpp"
#include "../workspaces/Workspaces.hpp"
#include "server-config.h"

using namespace rstudio;
using namespace rstudio::core;
using namespace rstudio::server;
using namespace boost::placeholders;

namespace {

// Created for each outstanding user's http get-session request. Stored in a list so we can
// keep track of each waiting response and respond when job status events change.
class UserModelRequest
{
public:

   UserModelRequest(boost::shared_ptr<http::AsyncConnection> pConnection,
                    const std::string& username,
                    const std::string& sessionId,
                    json::Array& fields,
                    bool includeJobs,
                    bool includeAllJobs,
                    bool includeProjects,
                    bool skipResults,
                    int64_t mostRecentTime) :
                        pConnection(pConnection),
                        username(username),
                        sessionId(sessionId),
                        fields(fields),
                        includeJobs(includeJobs),
                        includeAllJobs(includeAllJobs),
                        includeProjects(includeProjects),
                        skipResults(skipResults),
                        mostRecentTime(mostRecentTime) {
      //LOG_DEBUG_MESSAGE("Creating user model request for: " + username + " most recent time: " + std::to_string(mostRecentTime));
   }

   virtual ~UserModelRequest() {
      //LOG_DEBUG_MESSAGE("Destroying user model request for: " + username + " most recent time: " + std::to_string(mostRecentTime));
   }

   boost::shared_ptr<http::AsyncConnection> pConnection;
   std::string username;
   std::string sessionId;
   json::Array fields;
   bool includeJobs;
   bool includeAllJobs;
   bool includeProjects;
   bool skipResults;
   int64_t mostRecentTime;

   bool waiting = false;
   bool stale = false;
   std::chrono::steady_clock::time_point startTime = std::chrono::steady_clock::now();
};

// Manages the UserModelRequests for a given user
class UserModelManager
{
public:

   UserModelManager() {}

   virtual ~UserModelManager() {}

   std::vector<boost::shared_ptr<UserModelRequest>> pendingRequests;
   //std::chrono::steady_clock::time_point lastUpdateTime = std::chrono::steady_clock::now();
};

std::mutex s_modelMutex; // Lock for accessing the UserModelManagers and UserModelRequests
std::map<std::string, boost::shared_ptr<UserModelManager> > s_userModelManagers;

boost::shared_ptr<boost::asio::system_timer> s_modelTimer; // One timer responds to all model requests that have expired

static boost::posix_time::milliseconds s_pollInterval(250); // Don't want too many to accumulate since it will batch up traffic to job launcher

static std::chrono::seconds s_waitSeconds(29); // Max wait time for a model request with no changes

static std::set<std::string> s_migratedUsers;
static bool s_migrationEnabled = true;

void startModelRefresh(const std::string& username, std::vector<boost::shared_ptr<UserModelRequest>>& requestsToSend,
                       boost::shared_ptr<UserModelRequest> pNewRequest, int64_t lastMostRecentTime, const std::string& reason);

boost::shared_ptr<UserModelRequest> createUserModelRequest(boost::shared_ptr<http::AsyncConnection> pConnection,
                                                           const std::string& username,
                                                           const std::string& sessionId,
                                                           json::Array& fields,
                                                           bool includeJobs,
                                                           bool includeAllJobs,
                                                           bool includeProjects,
                                                           bool skipResults,
                                                           int64_t lastMostRecentTime)
{
   std::lock_guard<std::mutex> guard(s_modelMutex);

   auto userModelRequest = boost::shared_ptr<UserModelRequest>(new UserModelRequest(pConnection, username, sessionId, fields, includeJobs,
                                                                                    includeAllJobs, includeProjects, skipResults, lastMostRecentTime));

   auto mapIt = s_userModelManagers.find(username);
   boost::shared_ptr<UserModelManager> pModelManager;
   if (mapIt != s_userModelManagers.end())
      pModelManager = mapIt->second;
   else
   {
      pModelManager = boost::shared_ptr<UserModelManager>(new UserModelManager());
      s_userModelManagers[username] = pModelManager;
   }
   pModelManager->pendingRequests.push_back(userModelRequest);

   return userModelRequest;
}

bool removeUserModelRequest(boost::shared_ptr<UserModelRequest> pModelRequest)
{
   std::lock_guard<std::mutex> guard(s_modelMutex);

   auto mapIt = s_userModelManagers.find(pModelRequest->username);
   if (mapIt != s_userModelManagers.end())
   {
      auto pModelManager = mapIt->second;
      for (auto usersIt = pModelManager->pendingRequests.begin(); usersIt != pModelManager->pendingRequests.end(); ++usersIt)
      {
         if (*usersIt == pModelRequest)
         {
            pModelManager->pendingRequests.erase(usersIt);
            return false;
         }
      }
      if (pModelManager->pendingRequests.size() == 0)
          s_userModelManagers.erase(mapIt);
      return true;
   }
   else
      return false;
}

std::map<std::string,std::vector<boost::shared_ptr<UserModelRequest>>> getAllRequestsToSend()
{
   std::lock_guard<std::mutex> guard(s_modelMutex);

   std::map<std::string, std::vector<boost::shared_ptr<UserModelRequest>>> requestsToSend;

   for (auto usersIt = s_userModelManagers.begin(); usersIt != s_userModelManagers.end(); )
   {
      std::string username = usersIt->first;
      boost::shared_ptr<UserModelManager> pModelManager = usersIt->second;

      for (auto reqIt = pModelManager->pendingRequests.begin(); reqIt != pModelManager->pendingRequests.end(); )
      {
         std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
         boost::shared_ptr<UserModelRequest> pRequest = *reqIt;
         if (pRequest->waiting && (pRequest->stale || now - pRequest->startTime > s_waitSeconds))
         {
            requestsToSend[username].push_back(pRequest);
            reqIt = pModelManager->pendingRequests.erase(reqIt);
         }
         else
            ++reqIt;
      }

      if (pModelManager->pendingRequests.size() == 0)
         usersIt = s_userModelManagers.erase(usersIt);
      else
         ++usersIt;
   }
   return requestsToSend;
}

std::string getModelRequestDebugInfo()
{
   std::lock_guard<std::mutex> guard(s_modelMutex);

   bool first = true;
   std::string result;
   for (auto usersIt = s_userModelManagers.begin(); usersIt != s_userModelManagers.end(); ++usersIt)
   {
      if (!first)
         result += ", ";
      first = false;
      result += usersIt->first + ": ";
      boost::shared_ptr<UserModelManager> pModelManager = usersIt->second;

      for (auto reqIt = pModelManager->pendingRequests.begin(); reqIt != pModelManager->pendingRequests.end(); ++reqIt)
      {
         std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
         boost::shared_ptr<UserModelRequest> pRequest = *reqIt;
         double seconds = std::chrono::duration<double>(now - pRequest->startTime).count();

         result += " elapsed: " + std::to_string(seconds) + "s";
         if (pRequest->waiting)
            result += " waiting";
         if (pRequest->stale)
            result += " stale";
      }
   }
   return result;
}

// Returns and removes any model requests that are ready to receive a response for a given user. This lets us batch up these expensive operations
// that are often cancelled on the client anyway. If pNewRequest is supplied, it's a request that's caused an update that's deciding if it should
// wait or not. If it's already stale, it gets returned along with other requests ready for a response. That will cancel the wait and just return
// with the new "most recent time".
std::vector<boost::shared_ptr<UserModelRequest>> getUserRequestsToSend(const std::string& username,
                                   boost::shared_ptr<UserModelRequest> pNewRequest = nullptr,
                                   int64_t lastMostRecentTime = 0)
{
   std::lock_guard<std::mutex> guard(s_modelMutex);

   std::vector<boost::shared_ptr<UserModelRequest>> requestsToSend;

   auto mapIt = s_userModelManagers.find(username);
   if (mapIt != s_userModelManagers.end())
   {
      boost::shared_ptr<UserModelManager> pModelManager = mapIt->second;

      bool newRequestIsWaiting = true;
      bool newRequestFound = false;
      std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();

      for (auto reqIt = pModelManager->pendingRequests.begin(); reqIt != pModelManager->pendingRequests.end(); )
      {
         boost::shared_ptr<UserModelRequest> pRequest = *reqIt;

         // Is this pending model request ready for a response? If a change event came in after it started or it's time has expired.
         bool needsRefresh = pRequest->stale || now - pRequest->startTime > s_waitSeconds;
         // Need to avoid returning any new requests that have already made a call to rworkspaces.  So only checking
         // requests that are already waiting or match the pNewRequest.
         bool newRequest = pRequest == pNewRequest;
         if (newRequest)
         {
            // We were not asked to wait for the current model
            if (lastMostRecentTime <= 0)
               needsRefresh = true;
            newRequestFound = true;
         }
         if ((pRequest->waiting || newRequest) && needsRefresh)
         {
            if (newRequest)
               newRequestIsWaiting = false;
            requestsToSend.push_back(pRequest);
            reqIt = pModelManager->pendingRequests.erase(reqIt);
         }
         else
            ++reqIt;
      }
      if (pModelManager->pendingRequests.size() == 0)
      {
         s_userModelManagers.erase(mapIt);
      }

      // Since there are no responses to send - the new request will start waiting. Do this while we have the lock.
      if (pNewRequest && newRequestIsWaiting)
         pNewRequest->waiting = true;
      if (pNewRequest && !newRequestFound)
         LOG_ERROR_MESSAGE("Code error - did not find a model request expected");
   }
   return requestsToSend;
}

std::vector<boost::shared_ptr<UserModelRequest>> combineRequestsToSend(std::vector<boost::shared_ptr<UserModelRequest>> newRequests,
                                                                       std::vector<boost::shared_ptr<UserModelRequest>> oldRequests)
{
   std::vector<boost::shared_ptr<UserModelRequest>> result;
   for (auto it = newRequests.begin(); it != newRequests.end(); ++it)
      result.push_back(*it);
   for (auto it = oldRequests.begin(); it != oldRequests.end(); ++it)
      result.push_back(*it);
   return result;
}

void markRequestsAsStale(const std::string& username)
{
   std::lock_guard<std::mutex> guard(s_modelMutex);

   auto mapIt = s_userModelManagers.find(username);
   if (mapIt != s_userModelManagers.end())
   {
      boost::shared_ptr<UserModelManager> pModelManager = mapIt->second;

      for (auto reqIt = pModelManager->pendingRequests.begin(); reqIt != pModelManager->pendingRequests.end(); ++reqIt)
      {
         boost::shared_ptr<UserModelRequest> pRequest = *reqIt;
         pRequest->stale = true;
      }
   }
}

void flushAllReadyResponses()
{
   std::map<std::string,std::vector<boost::shared_ptr<UserModelRequest>>> requestsToSend = getAllRequestsToSend();
   int size = requestsToSend.size();
   if (size > 0)
   {
      if (size > 1) // Just in case these pile up... it would be good to see this
         LOG_DEBUG_MESSAGE("Refreshing: " + std::to_string(size) + " timed out users model requests");

      for (auto usersIt = requestsToSend.begin(); usersIt != requestsToSend.end(); ++usersIt)
      {
         // Start a separate model request for each user's pending requests
         std::string username = usersIt->first;
         startModelRefresh(username, usersIt->second, nullptr, 0, "timed out request");
      }
   }
   // Keep track of these if they pile up for some reason...
   if (log::isLogLevel(log::LogLevel::DEBUG_LEVEL))
   {
      static std::atomic<int> count{0};
      int currentCount = count.fetch_add(1);
      if (currentCount % 120 == 0) // log at most every once every 30s
      {
         std::string debugInfo = getModelRequestDebugInfo();
         if (!debugInfo.empty())
            LOG_DEBUG_MESSAGE("Pending user model requests: " + debugInfo);
      }
   }
}

void flushUserResponses(const std::string& username)
{
   std::vector<boost::shared_ptr<UserModelRequest>> requestsToSend = getUserRequestsToSend(username);
   if (requestsToSend.size() > 0)
   {
      if (requestsToSend.size() > 1)
         LOG_DEBUG_MESSAGE("Sending: " + std::to_string(requestsToSend.size()) + " delayed user model responses for user: " + username);
      startModelRefresh(username, requestsToSend, nullptr, 0, "job status changed");
   }
}

void checkForTimeouts(boost::system::error_code ec)
{
   if (ec == boost::asio::error::operation_aborted)
   {
      LOG_DEBUG_MESSAGE("Check for timeouts error - operation aborted");
      return;
   }

   flushAllReadyResponses();

   s_modelTimer->expires_after(std::chrono::milliseconds(s_pollInterval.total_milliseconds()));
   s_modelTimer->async_wait(checkForTimeouts);
}


bool isSessionId(const std::string& id)
{
   boost::regex expr("[a-z0-9]{8}");

   return boost::regex_match(id, expr);
}

std::string getSessionId(json::Object& session)
{
   std::string id;
   if (session.hasMember("id"))
   {
      json::Value idValue = session["id"];
      if (idValue.isString())
         id = idValue.getString();
   }

   return id;
}


std::string getStatusDetail(const std::string& sessionId, const std::string& activityState, const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
{
   for (auto job : jobs)
   {
      for (auto tag : job->tags)
      {
         if (tag == sessionId)
             return job->statusMessage;
      }
   }
   return std::string();
}

boost::posix_time::ptime getOptionalJsonMillisTime(const json::Object& json, const std::string& propName)
{
   double millisValue;
   core::Error error = json::getOptionalParam(json, propName, 0.0, &millisValue);
   if (error || millisValue == 0.0)
      return boost::posix_time::not_a_date_time;
   return date_time::timeFromMillisecondsSinceEpoch(millisValue);
}

std::string convertToLongProjectId(const std::string& projectId, const core::system::User& user)
{
   if (projectId.size() == 8)
        return core::r_util::ProjectId(projectId, user.getUserId()).asString();
   return projectId;
}

core::Error jsonToProject(const json::Object& jsonProj, const core::system::User& user, storage::ProjectMetadata* pProject)
{
   core::Error error = json::readObject(jsonProj,
                                        "id", pProject->projectId, "name", pProject->name, "display_name", pProject->displayName,
                                        "path", pProject->displayPath, "canonical_path", pProject->canonicalPath);
   if (error)
   {
      error.addProperty("description", "error reading first set of project properties");
      return error;
   }

   pProject->projectId = convertToLongProjectId(pProject->projectId, user);

   error = json::getOptionalParam(jsonProj, "launch_parameters", json::Object(), &(pProject->launchParams));
   if (error)
      return error;

   error = json::getOptionalParam(jsonProj, "project_paths", json::Array(), &(pProject->projectPaths));
   if (error)
      return error;

   pProject->created = getOptionalJsonMillisTime(jsonProj, "created");
   pProject->lastUsed = getOptionalJsonMillisTime(jsonProj, "last_used");

   error = json::getOptionalParam(jsonProj, "editors", json::Array(), &(pProject->editors));
   if (error)
      return error;

   error = json::getOptionalParam(jsonProj, "last_r_version", std::string(), &(pProject->lastRVersion));
   if (error)
      return error;

   error = json::getOptionalParam(jsonProj, "last_python_version", std::string(), &(pProject->lastPythonVersion));
   if (error)
      return error;

   error = json::getOptionalParam(jsonProj, "last_session_id", std::string(), &(pProject->lastSessionId));
   if (error)
      return error;

   error = json::getOptionalParam(jsonProj, "is_closed", false, &(pProject->isClosed));
   if (error)
      return error;

   std::string ownerUsername;

   error = json::getOptionalParam(jsonProj, "owner", std::string(), &ownerUsername);
   if (error)
      return error;

   if (ownerUsername.empty())
      ownerUsername = user.getUsername();

   int licensedUserFK;
   error = storage::getLicensedUserKeyForUsername(ownerUsername, licensedUserFK);
   if (error)
      return error;

   pProject->ownerId = licensedUserFK;

   if (user.getUsername() == ownerUsername)
      pProject->userId = licensedUserFK;
   else
   {
      error = storage::getLicensedUserKeyForUsername(user.getUsername(), licensedUserFK);
      if (error)
         return error;

      pProject->userId = licensedUserFK;
   }
   return core::Success();
}

core::Error jsonToSessionRecord(const json::Object& jsonSession, const core::system::User& user, storage::ActiveSessionRecord* pRecord)
{
   core::Error error = json::readObject(jsonSession,
                                        "id", pRecord->sessionId_,
                                        "activity_state", pRecord->activityState_);
   if (error)
   {
      error.addProperty("description", "error reading required session properties (id, activity_state)");
      return error;
   }

   error = json::getOptionalParam(jsonSession, "label", std::string(), &(pRecord->displayLabel_));
   if (error)
      return error;

   // If display_name is present but label was empty, use display_name
   if (pRecord->displayLabel_.empty())
   {
      error = json::getOptionalParam(jsonSession, "display_name", std::string(), &(pRecord->displayLabel_));
      if (error)
         return error;
   }

   std::string workbench;
   error = json::getOptionalParam(jsonSession, "workbench", std::string(kWorkbenchRStudio), &workbench);
   if (error)
      return error;
   pRecord->workbench_ = workbench;

   // created and last_used are millis-since-epoch doubles in the JSON
   pRecord->createdTimestampUTC_ = getOptionalJsonMillisTime(jsonSession, "created");
   if (pRecord->createdTimestampUTC_.is_not_a_date_time())
      pRecord->createdTimestampUTC_ = boost::posix_time::second_clock::universal_time();

   pRecord->lastUsedTimestampUTC_ = getOptionalJsonMillisTime(jsonSession, "last_used");
   if (pRecord->lastUsedTimestampUTC_.is_not_a_date_time())
      pRecord->lastUsedTimestampUTC_ = pRecord->createdTimestampUTC_;

   boost::posix_time::ptime lastStateUpdated = getOptionalJsonMillisTime(jsonSession, "last_state_updated");
   if (!lastStateUpdated.is_not_a_date_time())
      pRecord->lastStateUpdatedTimestampUTC_ = lastStateUpdated;

   // launch_parameters is a JSON object
   error = json::getOptionalParam(jsonSession, "launch_parameters", json::Object(), &(pRecord->launchParamsJson_));
   if (error)
      return error;

   // R version info
   std::string rVersion;
   error = json::getOptionalParam(jsonSession, "r_version", std::string(), &rVersion);
   if (!error && !rVersion.empty())
      pRecord->rVersion_ = rVersion;

   std::string rVersionLabel;
   error = json::getOptionalParam(jsonSession, "r_version_label", std::string(), &rVersionLabel);
   if (!error && !rVersionLabel.empty())
      pRecord->rVersionLabel_ = rVersionLabel;

   std::string rVersionHome;
   error = json::getOptionalParam(jsonSession, "r_version_home", std::string(), &rVersionHome);
   if (!error && !rVersionHome.empty())
      pRecord->rVersionHome_ = rVersionHome;

   // project - from file storage this is a path like "~/myproject/myproject.Rproj" or null
   // We need to convert it to a project_id for the DB
   std::string projectStr;
   error = json::getOptionalParam(jsonSession, "project", std::string(), &projectStr);
   if (!error && !projectStr.empty())
   {
      // Rworkspaces sends back the project id in the project json field for RStudio only
      if (pRecord->workbench_ == kWorkbenchRStudio)
         pRecord->project_ = projectStr;
      else
      {
         std::string projectId = storage::getProjectIdForPath(projectStr, user);
         if (projectId.empty())
            projectId = core::r_util::ProjectId(kProjectNoneId, user.getUserId()).asString();
         pRecord->project_ = projectId;
      }
   }
   else
   {
      // Check for project_id directly (some JSON has project_id instead of project path)
      std::string projectId;
      error = json::getOptionalParam(jsonSession, "project_id", std::string(), &projectId);
      if (!error && !projectId.empty() && projectId != kProjectNone && projectId != kProjectNoneId)
      {
         projectId = convertToLongProjectId(projectId, user);
         pRecord->project_ = projectId;
      }
   }

   // working directory
   std::string workingDir;
   error = json::getOptionalParam(jsonSession, "working_dir", std::string(), &workingDir);
   if (!error && !workingDir.empty())
   {
      pRecord->workingDirectory_ = FilePath::resolveAliasedPath(workingDir, user.getHomePath());
   }

   // boolean fields
   bool savePromptRequired = false;
   error = json::getOptionalParam(jsonSession, "save_prompt_required", false, &savePromptRequired);
   if (!error)
      pRecord->isSavePromptRequired_ = savePromptRequired;

   bool executing = false;
   error = json::getOptionalParam(jsonSession, "executing", false, &executing);
   if (!error)
      pRecord->isExecuting_ = executing;

   bool running = false;
   error = json::getOptionalParam(jsonSession, "running", false, &running);
   if (!error)
      pRecord->isRunning_ = running;

   // suspend_size
   int64_t suspendSize = 0;
   error = json::getOptionalParam(jsonSession, "suspend_size", (int64_t)0, &suspendSize);
   if (!error)
      pRecord->suspendSize_ = static_cast<int>(suspendSize);
   else
      pRecord->suspendSize_ = 0;

   // Get the licensed user FK
   int licensedUserFK;
   error = storage::getLicensedUserKeyForUsername(user.getUsername(), licensedUserFK);
   if (error)
      return error;
   pRecord->userFK_ = licensedUserFK;

   return core::Success();
}


json::Object projectToJson(const rstudio::server::storage::ProjectMetadata& project, const std::string& username)
{
   json::Object res;

   res["id"] = project.projectId;
   res["name"] = project.name;
   res["display_name"] = project.displayName;
   res["path"] = project.displayPath;
   res["canonical_path"] = project.canonicalPath;
   res["launch_parameters"] = project.launchParams;
   res["project_paths"] = project.projectPaths;
   res["created"] = (int64_t) date_time::millisecondsSinceEpoch(project.created);
   res["last_used"] = (int64_t) date_time::millisecondsSinceEpoch(project.lastUsed);
   res["editors"] = project.editors;
   res["last_r_version"] = project.lastRVersion;
   res["last_python_version"] = project.lastPythonVersion;
   res["last_session_id"] = project.lastSessionId;
   res["is_closed"] = project.isClosed;
   // TODO: Need to add this to the schema
   res["workspaces"] = json::Value();
   // TODO: Need to add this to the schema
   res["rstudioProject"] = true;
   res["not_found"] = false;
   res["owner"] = username;

   return res;
}

json::Array projectsToJson(const std::vector<rstudio::server::storage::ProjectMetadata>& projects, const std::string& username)
{
   json::Array results;

   for (auto project : projects)
      results.push_back(projectToJson(project, username));
   return results;
}

std::string replaceTilde(const std::string& inputPath, const core::system::User& user)
{
   std::string resPath = inputPath;
   std::string homePath = user.getHomePath().getAbsolutePath();
   if (boost::algorithm::starts_with(inputPath, homePath) && resPath.size() > homePath.size() + 1)
      return resPath = "~" + inputPath.substr(homePath.size());
   return resPath;
}

json::Object sessionRecordToJson(const rstudio::server::storage::ActiveSessionRecord& record,
                                 const std::string& hostPageUrl,
                                 const core::system::User& user,
                                 const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
{
   json::Object res;

   std::string project, shortProjectId;

   if (record.project_ == boost::none || record.project_.get().empty())
      shortProjectId = kProjectNoneId;
   else
   {
     std::string projectId = record.project_.get();
     // Convert from the short project id to the long
     if (projectId.size() == 8)
     {
        shortProjectId = projectId;
        projectId = core::r_util::ProjectId(projectId, user.getUserId()).asString();
     }
     else if (projectId.size() > 8)
        shortProjectId = projectId.substr(projectId.size() - 8);
     else
        shortProjectId = projectId;
     if (shortProjectId == kProjectNoneId)
         project = "";
      else
         project = storage::getProjectPath(projectId);
   }

   res["id"] = record.sessionId_;
   std::string sessionUrl = r_util::getSessionUrlForScope(r_util::getSessionScope(record.workbench_, record.sessionId_, shortProjectId, user.getUserId()), hostPageUrl);

   if (!project.empty() && (record.workbench_ == kWorkbenchVSCode || record.workbench_ == kWorkbenchPositron))
   {
      core::FilePath urlProjPath = FilePath::resolveAliasedPath(project, user.getHomePath());
      if (urlProjPath.getAbsolutePath() != user.getHomePath().getAbsolutePath())
      {
         if (boost::algorithm::ends_with(project, ".code-workspace"))
            sessionUrl = sessionUrl + "?workspace=" + urlProjPath.getAbsolutePath();
         else
            sessionUrl = sessionUrl + "?folder=" + urlProjPath.getAbsolutePath();
      }
   }

   res["url"] = sessionUrl;
   res["launch_parameters"] = record.launchParamsJson_;
   res["created"] = (int64_t) date_time::millisecondsSinceEpoch(record.createdTimestampUTC_);
   res["activity_state"] =  record.activityState_;
   res["label"] = record.displayLabel_;
   res["display_name"] = record.displayLabel_;

   if (record.lastStateUpdatedTimestampUTC_ != boost::none)
      res["last_state_updated"] = (int64_t) date_time::millisecondsSinceEpoch(record.lastStateUpdatedTimestampUTC_.get());
   else
      res["last_state_updated"] = json::Value();
   res["project"] = replaceTilde(project, user);
   res["status_detail"] = getStatusDetail(record.sessionId_, record.activityState_, jobs);
   res["last_used"] = (int64_t) date_time::millisecondsSinceEpoch(record.lastUsedTimestampUTC_);
   res["r_version"] = record.rVersion_.value_or("");
   if (record.workingDirectory_ != boost::none)
      res["working_dir"] = replaceTilde(record.workingDirectory_.get().getAbsolutePath(), user);
   else
      res["working_dir"] = "";
   res["project_id"] = shortProjectId;

   if (record.workbench_ == kWorkbenchRStudio && project.empty())
   {
      res["project"] = json::Value();
      res["project_id"] = kProjectNone;
   }
   res["running"] = record.isRunning_.value_or(false);
   res["workbench"] = record.workbench_;
   if (record.workbench_ == kWorkbenchRStudio)
   {
      res["r_version_label"] = record.rVersionLabel_.value_or("");
      res["r_version_home"] = record.rVersionHome_.value_or("");
      res["save_prompt_required"] = record.isSavePromptRequired_;
      res["executing"] = record.isExecuting_.value_or(false);
      res["suspend_size"] = record.suspendSize_;
   }

   return res;
}

json::Array getSessionRecordsAsJson(const std::vector<rstudio::server::storage::ActiveSessionRecord>& sessions,
                                    const std::string& hostPageUrl,
                                    const core::system::User& user,
                                    const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
{
   json::Array result;

   for (auto session : sessions)
      result.push_back(sessionRecordToJson(session, hostPageUrl, user, jobs));

   return result;
}

json::Object getSpecificSessionFromRecords(const std::vector<rstudio::server::storage::ActiveSessionRecord>& sessions,
                                           const std::string& sessionId,
                                           const std::string& hostPageUrl,
                                           const core::system::User& user,
                                           const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
{
   for (auto session : sessions)
   {
      if (session.sessionId_ == sessionId)
         return sessionRecordToJson(session, hostPageUrl, user, jobs);
   }
   return json::Object();
}

json::Object getSpecificSession(json::Array& sessions, const std::string& sessionId)
{
   for (json::Array::Iterator it =
             sessions.begin(); it != sessions.end(); ++it)
   {
      json::Object session = (*it).getObject();
      std::string cId = getSessionId(session);
      if (cId == sessionId)
         return session;
   }

   return json::Object();
}

int64_t getMostRecentSessionRecordTime(const std::vector<rstudio::server::storage::ActiveSessionRecord>& sessions, std::string *pMostRecentThing)
{
   int64_t mostRecentSessionTime = -1;

   for (auto session : sessions)
   {
      if (session.lastUsedTimestampUTC_ != boost::posix_time::not_a_date_time)
      {
         int64_t nextLastTime = static_cast<int64_t>(date_time::millisecondsSinceEpoch(session.lastUsedTimestampUTC_));
         if (nextLastTime > 0)
         {
            if (mostRecentSessionTime == -1 || mostRecentSessionTime < nextLastTime)
            {
               *pMostRecentThing = "session: " + session.sessionId_ + std::string(" in use");
               mostRecentSessionTime = nextLastTime;
            }
         }
      }
      if (session.lastStateUpdatedTimestampUTC_ != boost::none && session.lastStateUpdatedTimestampUTC_.get() != boost::posix_time::not_a_date_time)
      {
         int64_t nextLastTime = static_cast<int64_t>(date_time::millisecondsSinceEpoch(session.lastStateUpdatedTimestampUTC_.get()));
         if (nextLastTime > 0)
         {
            if (mostRecentSessionTime == -1 || mostRecentSessionTime < nextLastTime)
            {
               *pMostRecentThing = "session: " + session.sessionId_ + " state: " + session.activityState_;
               mostRecentSessionTime = nextLastTime;
            }
         }
      }
   }
   return mostRecentSessionTime;
}

int64_t getMostRecentSessionTime(json::Array& sessions, std::string *pMostRecentThing)
{
   int64_t mostRecentSessionTime = -1;
   for (json::Array::Iterator it = sessions.begin(); it != sessions.end(); ++it)
   {
      json::Value val = (*it);
      if (val.isObject())
      {
         json::Object session = val.getObject();
         double curLastTime;
         Error error = json::readObject(session, "last_used", curLastTime);
         if (!error)
         {
            int64_t nextLastTime = static_cast<int64_t>(curLastTime);
            if (nextLastTime > 0)
            {
               if (mostRecentSessionTime == -1 || mostRecentSessionTime < nextLastTime)
               {
                  std::string sessionId;
                  error = json::readObject(session, "id", sessionId);
                  if (!error)
                     *pMostRecentThing = "session: " + sessionId + std::string(" in use");
                  else
                     *pMostRecentThing = "invalid json for session: " + error.asString();
                  mostRecentSessionTime = nextLastTime;
               }
            }
         }
         error = json::readObject(session, "last_state_updated", curLastTime);
         if (!error)
         {
            int64_t nextLastTime = static_cast<int64_t>(curLastTime);
            if (nextLastTime > 0)
            {
               if (mostRecentSessionTime == -1 || mostRecentSessionTime < nextLastTime)
               {
                  std::string activityState, sessionId;
                  error = json::readObject(session, "activity_state", activityState);
                  if (!error)
                     error = json::readObject(session, "id", sessionId);

                  if (!error)
                     *pMostRecentThing = "session: " + sessionId + " state: " + activityState;
                  else
                     *pMostRecentThing = "invalid json for session: " + error.asString();
                  mostRecentSessionTime = nextLastTime;
               }
            }
         }
      }
   }
   return mostRecentSessionTime;
}

int64_t getMostRecentProjectTime(json::Array& projects, int *pNumProjects)
{
   int64_t mostRecentProjectTime = -1;
   for (json::Array::Iterator it = projects.begin(); it != projects.end(); ++it)
   {
      json::Value val = (*it);
      if (val.isObject())
      {
         json::Object project = val.getObject();
         double curLastTime;
         Error error = json::readObject(project, "last_used", curLastTime);
         if (!error)
         {
            int64_t nextLastTime = static_cast<int64_t>(curLastTime);
            if (nextLastTime > 0)
            {
               if (mostRecentProjectTime == -1 || mostRecentProjectTime < nextLastTime)
                  mostRecentProjectTime = nextLastTime;
            }
         }
         error = json::readObject(project, "created", curLastTime);
         if (!error)
         {
            int64_t nextLastTime = static_cast<int64_t>(curLastTime);
            if (nextLastTime > 0)
            {
               if (mostRecentProjectTime == -1 || mostRecentProjectTime < nextLastTime)
                  mostRecentProjectTime = nextLastTime;
            }
         }
         (*pNumProjects)++;
      }
   }
   return mostRecentProjectTime;
}

json::Array fetchSessionInfo(json::Array& sessions, json::Array& fields)
{
   if (fields.isEmpty())
   {
      return sessions;
   }

   json::Array result;
   for (json::Array::Iterator itSession =
             sessions.begin(); itSession != sessions.end(); ++itSession)
   {
      json::Object session = (*itSession).getObject();
      json::Object responseJson;

      for (json::Array::Iterator itFields =
             fields.begin(); itFields != fields.end(); ++itFields)
      {
         std::string fieldName = (*itFields).getString();
         if(session.hasMember(fieldName))
         {
            responseJson[fieldName] = session[fieldName];
         }
      }

      result.push_back(responseJson);
   }

   return result;
}

void copyJsonProperties(json::Object& to, json::Object& from, const std::vector<std::string>& props)
{
   for (const std::string& prop : props)
   {
      if (from.hasMember(prop))
         to[prop] = from[prop];
   }
}

void sendErrorResponses(std::vector<boost::shared_ptr<UserModelRequest>> pRequestsToSend, boost::shared_ptr<UserModelRequest> pNewRequest, const Error& error)
{
   for (auto pModelRequest : pRequestsToSend)
   {
      json::setJsonRpcError(error, &(pModelRequest->pConnection->response()));
      pModelRequest->pConnection->writeResponse();
   }
   if (pNewRequest)
   {
      json::setJsonRpcError(error, &(pNewRequest->pConnection->response()));
      pNewRequest->pConnection->writeResponse();

      if (!removeUserModelRequest(pNewRequest))
         LOG_DEBUG_MESSAGE("Did not find a new user model request to remove in sendErrorResponses");
   }
}

json::Array convertJobsToJson(const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
{
   json::Array result;
   for (auto job : jobs)
      result.push_back(job->toJson(false));
   return result;
}

json::Array getWorkbenchesEnabled()
{
   json::Array workbenches;

   if (rstudio::server::jupyter::options().labsEnabled())
      workbenches.push_back(json::Value(kWorkbenchJupyterLab));

   if (rstudio::server::jupyter::options().notebooksEnabled())
      workbenches.push_back(json::Value(kWorkbenchJupyterNotebook));

   if (rstudio::server::options().getOverlayOption(kRStudioProSessionsEnabled) == "1")
      workbenches.push_back(json::Value(kWorkbenchRStudio));

   if (rstudio::server::vscode::options().enabled())
      workbenches.push_back(json::Value(kWorkbenchVSCode));

   if (rstudio::server::positron::options().enabled())
      workbenches.push_back(json::Value(kWorkbenchPositron));

   return workbenches;
}

json::Object getWorkbenchTimeouts()
{
   json::Object workbenchTimeouts;

   if (rstudio::server::vscode::options().enabled())
      workbenchTimeouts[kWorkbenchVSCode] = rstudio::server::vscode::options().sessionTimeoutKillHours();

   if (rstudio::server::positron::options().enabled())
      workbenchTimeouts[kWorkbenchPositron] = rstudio::server::positron::options().sessionTimeoutKillHours();

   return workbenchTimeouts;
}

void cullAbandonedSessions(const std::string& username, std::vector<rstudio::server::storage::ActiveSessionRecord> *pSessions, const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
{
   boost::posix_time::ptime now = boost::posix_time::second_clock::universal_time();
   for (auto sit = pSessions->begin(); sit != pSessions->end(); sit++)
   {
      bool found = false;
      const storage::ActiveSessionRecord& session = *sit;
      std::string sessionId = session.sessionId_;

      // This is the only state we want to persist for a long time with no job
      if (session.activityState_ == core::r_util::kActivityStateSuspended)
         continue;

      for (auto jit = jobs.begin(); jit != jobs.end(); jit++) 
      {
         rstudio::job_launcher::impls::JobPtr job = *jit;
         bool isSession = false;
         found = false;
         for (auto tag : job->tags)
         {
            if (tag.size() == 8 && tag == sessionId)
               found = true;
            else if (tag == "rstudio-r-session")
               isSession = true;
         }
         if (isSession && found)
            break;
      }
      // Found no job for a failed session that was created a day ago - remove it... some failed sessions remain in the db
      // when using file-storage. These need to be cleaned up when switching to db-storage (or can be removed from the homepage)
      boost::posix_time::ptime lastUsedTime = session.lastUsedTimestampUTC_.is_not_a_date_time() ? 
                                                         session.createdTimestampUTC_ : session.lastUsedTimestampUTC_;
      if (lastUsedTime.is_not_a_date_time())
         continue; // Skip sessions with no timestamp data — can't determine age
      boost::posix_time::time_duration cullDuration = boost::posix_time::minutes(
                core::safe_convert::stringTo<int>(options().getOverlayOption(kFinishedSessionCullMinutes), 1440));
      boost::posix_time::time_duration lastUsedDuration = now - lastUsedTime;
      if (!found && lastUsedDuration > cullDuration)
      {
         size_t numRowsRemoved = 0;
         Error error = storage::deleteActiveSessionRecord(sessionId, &numRowsRemoved);
         if (error)
         {
            error.addProperty("description", "Error deleting session with no job: " + sessionId);
            LOG_ERROR(error);
         }
         else if (numRowsRemoved == 1)
            LOG_DEBUG_MESSAGE("Removed session with no job: " + username + ": " + sessionId + " in state: " + session.activityState_ +
                              " idle for: " + std::to_string(lastUsedDuration.total_seconds() / 60) + " minutes");
         else
            LOG_DEBUG_MESSAGE("Failed to remove session with no job: " + username + ": " + sessionId + " in state: " + session.activityState_);
      }
   }
}

void removeClosedProjects(std::vector<rstudio::server::storage::ProjectMetadata>* pProjects)
{
   for (auto it = pProjects->begin(); it != pProjects->end(); )
   {
      const storage::ProjectMetadata& proj = *it;
      if (proj.isClosed)
         it = pProjects->erase(it);
      else
         ++it;
   }
}

bool needsProjects(std::vector<boost::shared_ptr<UserModelRequest>> pRequestsToSend, boost::shared_ptr<UserModelRequest> pNewRequest)
{
   if (pNewRequest && pNewRequest->includeProjects)
      return true;

   for (auto modelRequest : pRequestsToSend)
      if (modelRequest->includeProjects)
         return true;
   return false;
}

// Called once we have the list of jobs to get the sessions + projects from the DB
// and send the response to all pending model requests.
void handleWorkspaceModelFromDB(boost::shared_ptr<http::AsyncConnection> pConnection,
                                const std::string& username,
                                std::vector<boost::shared_ptr<UserModelRequest>> pRequestsToSend,
                                boost::shared_ptr<UserModelRequest> pNewRequest,
                                int64_t lastMostRecentTime,
                                const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs,
                                const core::Error& jobsError)
{
   std::vector<rstudio::server::storage::ProjectMetadata> projects;
   std::vector<rstudio::server::storage::ActiveSessionRecord> sessionRecords;

   int numProjects = 0;

   if (needsProjects(pRequestsToSend, pNewRequest))
   {
      Error error = rstudio::server::storage::getProjectMetadata(username, &projects);
      if (error)
      {
         error.addProperty("description", "Failed to read projects from database");
         LOG_ERROR(error);
      }
      else
      {
         removeClosedProjects(&projects);
         numProjects = projects.size();
      }
   }

   Error error = rstudio::server::storage::getActiveSessionRecords(username, &sessionRecords);
   if (error)
   {
      LOG_ERROR(error);
      sendErrorResponses(pRequestsToSend, pNewRequest, error);
      return;
   }

   // Any sessions with no jobs that are not recent should just be removed from the DB
   cullAbandonedSessions(username, &sessionRecords, jobs);

   boost::shared_ptr<UserModelRequest> pModelRequest;
   if (pNewRequest)
      pModelRequest = pNewRequest;
   else
      pModelRequest = pRequestsToSend[0];

   std::string mostRecentThing;

   int64_t mostRecentTime = getMostRecentSessionRecordTime(sessionRecords, &mostRecentThing);

   std::vector<rstudio::job_launcher::impls::JobPtr> filteredJobs;
   int numJobs = 0;

   for (auto job : jobs)
   {
      bool skip = false;
      for (const std::string& tag : job->tags)
      {
         if (tag == "rstudio-r-session")
         {
            skip = true;
            break;
         }
      }
      if (!skip)
         filteredJobs.push_back(job);
      int64_t lastUpdateMillis = date_time::millisecondsSinceEpoch(job->lastUpdateTime);
      if (lastUpdateMillis > 0 && lastUpdateMillis > mostRecentTime)
      {
         mostRecentTime = lastUpdateMillis;
         mostRecentThing = "job: " + job->id + " with status: " + job->status;
      }
      numJobs++;
   }

   for (auto proj : projects)
   {
      int64_t createdMillis = date_time::millisecondsSinceEpoch(proj.created);
      if (createdMillis > 0 && createdMillis > mostRecentTime)
      {
         mostRecentTime = createdMillis;
         mostRecentThing = "project: " + proj.name + ": " + proj.projectId;
      }
   }

   if (mostRecentTime == -1)
   {
      mostRecentTime = 1;
      mostRecentThing = "No sessions, projects, or jobs";
   }

   if (mostRecentTime > lastMostRecentTime)
   {
      if (lastMostRecentTime > 0)
         LOG_DEBUG_MESSAGE("User model request - not waiting as: " + mostRecentThing + " has a more recent time: " + std::to_string(mostRecentTime) + " than last time: " + std::to_string(lastMostRecentTime) + " for: " + pModelRequest->pConnection->request().debugInfo());
      lastMostRecentTime = 0; // Force a refresh if anything is newer than the last request
   }

   // Now that we have an updated model, figure out which responses to send this to that are pending.  If this new request
   // is not ready for a response, it gets marked as 'waiting' and won't be returned in the list even if other requests are ready.
   std::vector<boost::shared_ptr<UserModelRequest>> newRequestsToSend = getUserRequestsToSend(username, pNewRequest, lastMostRecentTime);
   if (newRequestsToSend.size() == 0 && pRequestsToSend.size() == 0)
   {
      if (pNewRequest)
         LOG_DEBUG_MESSAGE("Waiting for changes for model request: " + pNewRequest->pConnection->request().debugInfo());
      else
         LOG_DEBUG_MESSAGE("Unexpected case in get session");
      return;
   }

   // Merge any previous and new requests that can use this response
   std::vector<boost::shared_ptr<UserModelRequest>> allRequestsToSend = combineRequestsToSend(pRequestsToSend, newRequestsToSend);

   if (allRequestsToSend.size() > 1)
      LOG_DEBUG_MESSAGE("Sending model response to: " + std::to_string(allRequestsToSend.size()) + " outstanding responses");

   std::string userDisplayName = username;
   core::system::User user;
   Error userError = system::getUserFromUsername(username, user);
   if (!userError)
   {
      std::string displayName = user.getRealName();
      if (!displayName.empty())
          userDisplayName = displayName;
   }

   user_profiles::UserProfile profile = user_profiles::profileForUser(username);
   int sessionLimit = profile.sessionLimit != boost::none ? profile.sessionLimit.get() : 0;

   // In case there are multiple pending responses for the same user - reply to them all with the same model
   // filtered by their input parameters.
   for (boost::shared_ptr<UserModelRequest> pNextRequest : allRequestsToSend)
   {
      json::Array activeSessions;

      std::string sessionId = pNextRequest->sessionId;
      bool includeProjects = pNextRequest->includeProjects;
      bool includeJobs = pNextRequest->includeJobs;
      bool includeAllJobs = pNextRequest->includeAllJobs;
      bool skipResults = pNextRequest->skipResults;
      json::Array fields = pNextRequest->fields;
      boost::shared_ptr<http::AsyncConnection> pConnection = pNextRequest->pConnection;

      std::string hostPageUrl = pConnection->request().headerValue("referer");

      if (!sessionId.empty())
      {
         json::Object session = getSpecificSessionFromRecords(sessionRecords, sessionId, hostPageUrl, user, jobs);
         if (!session.isEmpty())
            activeSessions.push_back(session);
      }
      else
         activeSessions = getSessionRecordsAsJson(sessionRecords, hostPageUrl, user, jobs);

      json::Array sessionsJson = fetchSessionInfo(activeSessions, fields);

      json::Object resultObj;
      resultObj["sessions"] = sessionsJson;

      // rworkspaces timestamp is the time right before the response, used by rworkspaces to lower the 30s timeout if things back up.
      // but since get_session never uses the timestamp param to rworkspaces we can repurpose this field to the "most recent time" so that
      // the homepage code doesn't have to juggle two values.
      resultObj["timestamp"] = mostRecentTime;

      resultObj["username"] = username;
      // For rworkspaces, this used to be the effective-id of rworkspaces -> username but since we now
      // have already canonicalized the username in the server, this should always match.
      resultObj["systemUsername"] = username;
      resultObj["userDisplayName"] = userDisplayName;

      if (includeProjects)
      {
         resultObj["launcher_sessions"] = server::job_launcher::launcherSessionsEnabled() ? true : false;
         if (jobsError)
            resultObj["jobs_error"] = jobsError.getSummary();
         else
            resultObj["jobs_error"] = json::Value();
#ifdef NDEBUG
         resultObj["debug_build"] = false;
#else
         resultObj["debug_build"] = true;
#endif
         resultObj["workbenches"] = getWorkbenchesEnabled();
         resultObj["workbench_session_timeout_kill_hours"] = getWorkbenchTimeouts();

         if (rstudio::server::positron::options().enabled() && rstudio::server::positron::options().clearBrowserState())
            resultObj["clear_positron_db_on_logout"] = false;

         if (rstudio::server::vscode::options().enabled() && rstudio::server::vscode::options().clearBrowserState())
            resultObj["clear_vscode_db_on_logout"] = false;

         resultObj["version"] = RSTUDIO_VERSION;
         resultObj["commit"] = RSTUDIO_GIT_COMMIT;
         resultObj["build"] = RSTUDIO_BUILD_ID;
         resultObj["release_name"] = RSTUDIO_RELEASE_NAME;
         resultObj["copyright_year"] = RSTUDIO_COPYRIGHT_YEAR;

         resultObj["empty_project_id"] = kProjectNoneId;
         resultObj["workspaces_project_id"] = kWorkspacesId;

         // Using relative URLs here - rworkspaces bases it on the 'referer' page which should be /s/<special-workspaces-id>/workspaces so trying
         // relative URLs here rather than using referer like in rworkspaces as the prefix (but basing it on referer would probably work too..?)
         resultObj["new_session_url"] = "new_session";
         resultObj["new_project_url"] = "new_session?action=new_project";
         resultObj["open_project_url"] = "new_session?action=open_project";

         resultObj["user_limit_status"] = workspaces::getUserLimitStatus();

         resultObj["remaining_sessions"] = sessionLimit - sessionRecords.size();

         resultObj["projects"] = projectsToJson(projects, username);

         // TODO: get these from the database
         resultObj["recently_published"] = json::Array();
         resultObj["notebooks"] = json::Array();
         resultObj["shared_projects"] = json::Array();
      }

      if (includeJobs)
         resultObj["jobs"] = convertJobsToJson(filteredJobs);
      if (includeAllJobs)
         resultObj["jobs"] = convertJobsToJson(jobs);

      json::JsonRpcResponse rpcResponse;
      if (!skipResults)
      {
         // wraps response in a results object ala json rpc spec
         rpcResponse.setResult(resultObj);
      }
      else // old homepage workspaces/model format
      {
         // Use our object with sessions, projects, jobs, etc. at the top level of the response
         rpcResponse.setResponse(resultObj);
      }

      json::setJsonRpcResponse(rpcResponse, &(pConnection->response()));

      LOG_DEBUG_MESSAGE("Sending reply to user model: " + std::to_string(sessionsJson.getSize()) + " sessions, " + std::to_string(numJobs) +
                        " jobs, " + std::to_string(numProjects) + " projects, and new most recent time: " + std::to_string(mostRecentTime) +
                        " from: " + mostRecentThing + " for: " + pConnection->request().debugInfoFinal());

      pConnection->writeResponse();
   }
}

void migrateProjects(const json::Array& jsonProjects, const std::string& username)
{
   std::vector<storage::ProjectMetadata> dbProjects;

   core::system::User user;
   Error userError = system::getUserFromUsername(username, user);
   if (userError)
   {
      LOG_ERROR(userError);
      return;
   }

   Error error = rstudio::server::storage::getProjectMetadata(username, &dbProjects);
   if (error)
   {
      error.addProperty("description", "Trying to load current db projects for migration from file-system ");
      LOG_ERROR(error);
      return;
   }

   // Build an index of existing DB projects keyed by project_id, along with their last_used time
   std::map<std::string, int64_t> projectIndex;
   for (const auto& dbProject : dbProjects)
   {
      int64_t dbLastUsed = -1;
      if (dbProject.lastUsed != boost::posix_time::not_a_date_time)
         dbLastUsed = static_cast<int64_t>(date_time::millisecondsSinceEpoch(dbProject.lastUsed));
      projectIndex[dbProject.projectId] = dbLastUsed;
   }

   LOG_DEBUG_MESSAGE("Migrating file system projects to the db for user: " + username + " with: " + std::to_string(dbProjects.size()) + " existing db and " + std::to_string(jsonProjects.getSize()) + " found from rworkspaces in the homedir");

   for (auto jsonProjectVal : jsonProjects) 
   {
      if (!jsonProjectVal.isObject())
         continue;
      const json::Object& jsonProject = jsonProjectVal.getObject();
         
      std::string jsonProjectId;
      error = json::readObject(jsonProject, "id", jsonProjectId);
      if (error)
         continue;
      jsonProjectId = convertToLongProjectId(jsonProjectId, user);

      auto dbIt = projectIndex.find(jsonProjectId);
      if (dbIt == projectIndex.end())
      {
         // Project doesn't exist in DB - insert it
         storage::ProjectMetadata newProject; 
         core::Error jsonProjError = jsonToProject(jsonProject, user, &newProject);
         if (jsonProjError)
            LOG_ERROR(jsonProjError);
         else
         {
            // Ignore these - caused by a bug in the VS Code extension would create projects without a path that filled up pwb/recent_projects
            if (newProject.displayPath.empty() && newProject.canonicalPath.empty())
               continue;
            core::Error projError = storage::insertProjectMetadata(newProject, username);
            if (!projError)
               LOG_DEBUG_MESSAGE("Migrated project: " + newProject.name + " with id: " + newProject.projectId + " and path: " + newProject.displayPath);
            else
               LOG_ERROR_MESSAGE("Error adding db project for existing workspaces project: " + newProject.name + " with id: " + newProject.projectId + " and path: " + newProject.displayPath + ": " + projError.asString());
         }
      }
      else
      {
         // Project already exists in DB - check if the file-system version is more recent
         boost::posix_time::ptime jsonLastUsed = getOptionalJsonMillisTime(jsonProject, "last_used");
         int64_t jsonLastUsedMillis = -1;
         if (!jsonLastUsed.is_not_a_date_time())
            jsonLastUsedMillis = static_cast<int64_t>(date_time::millisecondsSinceEpoch(jsonLastUsed));

         if (jsonLastUsedMillis > dbIt->second)
         {
            storage::ProjectMetadata newProject;
            core::Error jsonProjError = jsonToProject(jsonProject, user, &newProject);
            if (jsonProjError)
            {
               LOG_ERROR(jsonProjError);
               continue;
            }

            // Build an update with the fields from the file-system version
            storage::ProjectMetadataUpdate update;
            update.projectId = newProject.projectId;
            update.name = newProject.name;
            update.canonicalPath = newProject.canonicalPath;
            update.displayPath = newProject.displayPath;
            update.displayName = newProject.displayName;
            update.lastRVersion = newProject.lastRVersion;
            update.lastPythonVersion = newProject.lastPythonVersion;
            update.lastSessionId = newProject.lastSessionId;
            update.lastUsed = newProject.lastUsed;
            update.isClosed = newProject.isClosed;

            auto updateResult = storage::updateProjectMetadata(update, username);
            if (updateResult && updateResult.value() > 0)
               LOG_DEBUG_MESSAGE("Updated project from migration: " + newProject.name + " with id: " + newProject.projectId +
                                 " (file-system was more recent: " + std::to_string(jsonLastUsedMillis) + " > " + std::to_string(dbIt->second) + ")");
            else if (!updateResult)
               LOG_ERROR_MESSAGE("Error updating db project from migration: " + newProject.name + " with id: " + newProject.projectId + ": " + updateResult.error().asString());
         }
      }
   }
}

// Helper to get the most recent timestamp from a session record (max of last_used and last_state_updated)
int64_t getSessionRecordMostRecentTime(const storage::ActiveSessionRecord& record)
{
   int64_t mostRecent = -1;
   if (record.lastUsedTimestampUTC_ != boost::posix_time::not_a_date_time)
   {
      int64_t t = static_cast<int64_t>(date_time::millisecondsSinceEpoch(record.lastUsedTimestampUTC_));
      if (t > mostRecent)
         mostRecent = t;
   }
   if (record.lastStateUpdatedTimestampUTC_ != boost::none && record.lastStateUpdatedTimestampUTC_.get() != boost::posix_time::not_a_date_time)
   {
      int64_t t = static_cast<int64_t>(date_time::millisecondsSinceEpoch(record.lastStateUpdatedTimestampUTC_.get()));
      if (t > mostRecent)
         mostRecent = t;
   }
   return mostRecent;
}

// Helper to get the most recent timestamp from a JSON session (max of last_used and last_state_updated)
int64_t getJsonSessionMostRecentTime(const json::Object& jsonSession)
{
   int64_t mostRecent = -1;

   double lastUsed = 0.0;
   core::Error error = json::getOptionalParam(jsonSession, "last_used", 0.0, &lastUsed);
   if (!error && lastUsed > 0.0)
   {
      int64_t t = static_cast<int64_t>(lastUsed);
      if (t > mostRecent)
         mostRecent = t;
   }

   double lastStateUpdated = 0.0;
   error = json::getOptionalParam(jsonSession, "last_state_updated", 0.0, &lastStateUpdated);
   if (!error && lastStateUpdated > 0.0)
   {
      int64_t t = static_cast<int64_t>(lastStateUpdated);
      if (t > mostRecent)
         mostRecent = t;
   }

   return mostRecent;
}

void migrateSessions(const json::Array& jsonSessions, const std::string& username)
{
   std::vector<storage::ActiveSessionRecord> dbSessions;

   core::system::User user;
   Error userError = system::getUserFromUsername(username, user);
   if (userError)
   {
      LOG_ERROR(userError);
      return;
   }

   Error error = rstudio::server::storage::getActiveSessionRecords(username, &dbSessions);
   if (error)
   {
      error.addProperty("description", "Trying to load current db sessions for migration from file-system");
      LOG_ERROR(error);
      return;
   }

   // Build an index of existing DB sessions keyed by session_id, along with their most recent timestamp
   std::map<std::string, int64_t> dbSessionIndex;
   for (const auto& dbSession : dbSessions)
      dbSessionIndex[dbSession.sessionId_] = getSessionRecordMostRecentTime(dbSession);

   LOG_DEBUG_MESSAGE("Migrating file system sessions to the db for user: " + username + " with: " +
                     std::to_string(dbSessions.size()) + " existing db and " + std::to_string(jsonSessions.getSize()) +
                     " found from rworkspaces in the homedir");

   for (auto jsonSessionVal : jsonSessions)
   {
      if (!jsonSessionVal.isObject())
         continue;
      const json::Object& jsonSession = jsonSessionVal.getObject();

      std::string jsonSessionId;
      error = json::readObject(jsonSession, "id", jsonSessionId);
      if (error || jsonSessionId.empty())
         continue;

      storage::ActiveSessionRecord newRecord;
      core::Error jsonError = jsonToSessionRecord(jsonSession, user, &newRecord);
      if (jsonError)
      {
         LOG_ERROR(jsonError);
         continue;
      }

      auto dbIt = dbSessionIndex.find(jsonSessionId);
      if (dbIt == dbSessionIndex.end())
      {
         // Session doesn't exist in DB - insert it
         core::Error insertError = storage::insertActiveSessionRecord(newRecord, username);
         if (!insertError)
            LOG_DEBUG_MESSAGE("Migrated session: " + jsonSessionId + " in state: " + newRecord.activityState_);
         else
            LOG_ERROR_MESSAGE("Error adding db session for existing file-system session: " + jsonSessionId + ": " + insertError.asString());
      }
      else
      {
         // Session already exists in DB - check if the file-system version is more recent
         int64_t jsonMostRecent = getJsonSessionMostRecentTime(jsonSession);
         int64_t dbMostRecent = dbIt->second;

         if (jsonMostRecent > dbMostRecent)
         {
            size_t numUpdated = 0;
            core::Error updateError = storage::updateActiveSessionRecord(newRecord, username, &numUpdated);
            if (!updateError && numUpdated > 0)
               LOG_DEBUG_MESSAGE("Updated session from migration: " + jsonSessionId + " (file-system was more recent: " +
                                 std::to_string(jsonMostRecent) + " > " + std::to_string(dbMostRecent) + ")");
            else if (updateError)
               LOG_ERROR_MESSAGE("Error updating db session from file-system: " + jsonSessionId + ": " + updateError.asString());
         }
      }
   }
}

void handleSessionRpcResponse(const std::string& username, std::vector<boost::shared_ptr<UserModelRequest>> pRequestsToSend,
                              boost::shared_ptr<UserModelRequest> pNewRequest, int64_t lastMostRecentTime, bool migrateUser, const http::Response& response)
{
   std::string responseBody = response.body();
   json::Value responseVal;
   if (responseVal.parse(responseBody) || !responseVal.isObject())
   {
      Error error = Error(json::errc::Unauthorized, "Response from workspaces request is not a JSON object.", ERROR_LOCATION);
      LOG_ERROR(error);
      sendErrorResponses(pRequestsToSend, pNewRequest, error);
      return;
   }

   boost::shared_ptr<UserModelRequest> pModelRequest;
   if (pNewRequest)
      pModelRequest = pNewRequest;
   else
      pModelRequest = pRequestsToSend[0];

   json::Object model = responseVal.getObject();

   int64_t mostRecentTime = -1;
   std::string mostRecentThing;

   json::Array sessions;
   if (model.hasMember("sessions"))
   {
      json::Value sessionsVal = model["sessions"];
      if (sessionsVal.isArray())
      {
         sessions = sessionsVal.getArray();
         mostRecentTime = getMostRecentSessionTime(sessions, &mostRecentThing);
      }
   }

   json::Array filteredJobs;
   json::Array allJobs;
   int numJobs = 0;
   if (model.hasMember("jobs"))
   {
      json::Value jobsVal = model["jobs"];
      if (jobsVal.isArray())
      {
         allJobs = jobsVal.getArray();
         for (json::Value jobVal : allJobs)
         {
            if (!jobVal.isObject())
               continue;
            json::Object job = jobVal.getObject();
            bool skip = false;
            if (job.hasMember("tags"))
            {
               json::Value tagsVal = job["tags"];
               if (tagsVal.isArray())
               {
                  for (json::Value tag : tagsVal.getArray())
                  {
                     // all pwb sessions have this tag, not just rstudio
                     if (tag.isString() && tag.getString() == std::string("rstudio-r-session"))
                     {
                         skip = true;
                         break;
                     }
                  }
               }
            }
            if (!skip)
               filteredJobs.push_back(job);
            std::string lastUpdateTimeString;
            Error error = json::readObject(job, "lastUpdateTime", lastUpdateTimeString);
            if (!error)
            {
               boost::posix_time::ptime lastUpdateTime;
               if (!date_time::parseUtcTimeFromIso8601String(lastUpdateTimeString, &lastUpdateTime))
                  LOG_ERROR_MESSAGE("Invalid date time string returned from job: " + lastUpdateTimeString);
               else
               {
                  int64_t lastUpdateMillis = date_time::millisecondsSinceEpoch(lastUpdateTime);
                  if (lastUpdateMillis > 0 && lastUpdateMillis > mostRecentTime)
                  {
                     mostRecentTime = lastUpdateMillis;
                     std::string jobStatus, jobId;
                     error = json::getOptionalParam(job, "status", std::string("<no-status>"), &jobStatus);
                     if (!error)
                        error = json::getOptionalParam(job, "id", std::string("<id>"), &jobId);
                     mostRecentThing = "job: " + jobId + " with status: " + jobStatus;
                  }
               }
            }
            else
               LOG_DEBUG_MESSAGE("Job is missing lastUpdateTime");
            numJobs++;
         }
      }
   }

   json::Array projects;
   int numProjects = 0;
   if (model.hasMember("projects"))
   {
      json::Value projectsVal = model["projects"];
      if (projectsVal.isArray())
      {
         projects = projectsVal.getArray();

         int64_t mostRecentProjectTime = getMostRecentProjectTime(projects, &numProjects);
         if (mostRecentProjectTime > mostRecentTime)
         {
            mostRecentTime = mostRecentProjectTime;
            mostRecentThing = "project";
         }

         if (migrateUser)
            migrateProjects(projects, username);
      }
   }

   if (migrateUser)
      migrateSessions(sessions, username);

   if (mostRecentTime == -1)
   {
      mostRecentTime = 1;
      mostRecentThing = "No sessions, projects, or jobs";
   }

   if (mostRecentTime > lastMostRecentTime)
   {
      if (lastMostRecentTime > 0)
         LOG_DEBUG_MESSAGE("User model request - not waiting as: " + mostRecentThing + " has a more recent time: " + std::to_string(mostRecentTime) + " than last time: " + std::to_string(lastMostRecentTime) + " for: " + pModelRequest->pConnection->request().debugInfo());
      lastMostRecentTime = 0; // Force a refresh if anything is newer than the last request
   }

   // Now that we have an updated model, figure out which responses to send this to that are pending.  If this new request
   // is not ready for a response, it gets marked as 'waiting' and won't be returned in the list even if other requests are ready.
   std::vector<boost::shared_ptr<UserModelRequest>> newRequestsToSend = getUserRequestsToSend(username, pNewRequest, lastMostRecentTime);
   if (newRequestsToSend.size() == 0 && pRequestsToSend.size() == 0)
   {
      if (pNewRequest)
         LOG_DEBUG_MESSAGE("Waiting for changes for model request: " + pNewRequest->pConnection->request().debugInfo());
      else
         LOG_DEBUG_MESSAGE("Unexpected case in get session");
      return;
   }

   // Merge any previous and new requests that can use this response
   std::vector<boost::shared_ptr<UserModelRequest>> allRequestsToSend = combineRequestsToSend(pRequestsToSend, newRequestsToSend);

   if (allRequestsToSend.size() > 1)
      LOG_DEBUG_MESSAGE("Sending model response to: " + std::to_string(allRequestsToSend.size()) + " outstanding responses");

   std::string userDisplayName = username;
   core::system::User user;
   Error userError = system::getUserFromUsername(username, user);
   if (!userError)
   {
      std::string displayName = user.getRealName();
      if (!displayName.empty())
          userDisplayName = displayName;
   }

   // In case there are multiple pending responses for the same user - reply to them all with the same model
   // filtered by their input parameters.
   for (boost::shared_ptr<UserModelRequest> pNextRequest : allRequestsToSend)
   {
      json::Array activeSessions;

      std::string sessionId = pNextRequest->sessionId;
      bool includeProjects = pNextRequest->includeProjects;
      bool includeJobs = pNextRequest->includeJobs;
      bool includeAllJobs = pNextRequest->includeAllJobs;
      bool skipResults = pNextRequest->skipResults;
      json::Array fields = pNextRequest->fields;
      boost::shared_ptr<http::AsyncConnection> pConnection = pNextRequest->pConnection;

      if (!sessionId.empty())
      {
         json::Object session = getSpecificSession(sessions, sessionId);
         activeSessions.push_back(session);
      }
      else
         activeSessions = sessions;
      json::Array result = fetchSessionInfo(activeSessions, fields);

      json::Object resultObj;
      resultObj["sessions"] = result;

      //resultObj["most_recent_time"] = mostRecentTime;
      //resultObj["timestamp"] = model["timestamp"];
      // rworkspaces timestamp is the time right before the response, used by rworkspaces to lower the 30s timeout if things back up.
      // but since get_session never uses the timestamp param to rworkspaces we can repurpose this field to the "most recent time" so that
      // the homepage code doesn't have to juggle two values.
      resultObj["timestamp"] = mostRecentTime;

      if (model.hasMember("username"))
         resultObj["username"] = model["username"];
      if (model.hasMember("systemUsername"))
         resultObj["systemUsername"] = model["systemUsername"];
      resultObj["userDisplayName"] = userDisplayName;

      if (includeProjects)
      {
         if (model.hasMember("shared_projects"))
            resultObj["shared_projects"] = model["shared_projects"];
         if (model.hasMember("recently_published"))
            resultObj["recently_published"] = model["recently_published"];

         if (model.hasMember("launcher_sessions"))
            resultObj["launcher_sessions"] = model["launcher_sessions"];
         if (model.hasMember("jobs_error"))
            resultObj["jobs_error"] = model["jobs_error"];
         if (model.hasMember("debug_build"))
            resultObj["debug_build"] = model["debug_build"];
         if (model.hasMember("workbenches"))
            resultObj["workbenches"] = model["workbenches"];
         if (model.hasMember("workbench_session_timeout_kill_hours"))
            resultObj["workbench_session_timeout_kill_hours"] = model["workbench_session_timeout_kill_hours"];

         std::vector<std::string> props = {"version", "commit", "build", "release_name", "copyright_year", "empty_project_id",
                                          "workspaces_project_id", "new_session_url", "new_project_url", "open_project_url", "user_limit_status", "remaining_sessions"};
         copyJsonProperties(resultObj, model, props);

         resultObj["projects"] = projects;
         if (model.hasMember("notebooks"))
            resultObj["notebooks"] = model["notebooks"];
      }

      if (includeJobs)
         resultObj["jobs"] = filteredJobs;
      if (includeAllJobs)
         resultObj["jobs"] = allJobs;

      json::JsonRpcResponse rpcResponse;
      if (!skipResults)
      {
         // wraps response in a results object ala json rpc spec
         rpcResponse.setResult(resultObj);
      }
      else // old homepage workspaces/model format
      {
         // Use our object with sessions, projects, jobs, etc. at the top level of the response
         rpcResponse.setResponse(resultObj);
      }

      json::setJsonRpcResponse(rpcResponse, &(pConnection->response()));

      LOG_DEBUG_MESSAGE("Sending reply to user model: " + std::to_string(result.getSize()) + " sessions, " + std::to_string(numJobs) +
                        " jobs, " + std::to_string(numProjects) + " projects, and new most recent time: " + std::to_string(mostRecentTime) +
                        " from: " + mostRecentThing + " for: " + pConnection->request().debugInfoFinal());

      //LOG_DEBUG_MESSAGE("Model response: " + resultObj.writeFormatted());

      pConnection->writeResponse();
   }
}

void sendGetJobsForWorkspacesModel(const std::string& username,
                                   rstudio::job_launcher::client::GetJobsCompletionHandler responseHandler,
                                   core::http::ErrorHandler errorHandler)
{
   std::vector<std::string> fields = {
     "host",
     "resourceProfile",
     "queue",
     "container",
     "lastUpdateTime",
     "name",
     "user",
     "status",
     "statusMessage",
     "submissionTime",
     "tags",
     "workingDirectory",
     "exitCode"
   };

   auto onComplete = [=](const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
   {
      responseHandler(jobs);
   };

   auto onError = [=](const core::Error& error)
   {
      errorHandler(error);
   };

   LOG_DEBUG_MESSAGE("- Start getJobs for workspace/model for: " + username);
   server::job_launcher::launcherClient()->getJobs(fields, {}, {},
                                                   username, onComplete, onError);
}

void handleMigrateErrorResponses(const std::string& username, std::vector<boost::shared_ptr<UserModelRequest>> requestsToSend,
                                 boost::shared_ptr<UserModelRequest> pNewRequest, int64_t lastMostRecentTime,
                                 bool migrateUser, const Error& error)
{
   boost::shared_ptr<UserModelRequest> pModelRequest;
   if (pNewRequest)
      pModelRequest = pNewRequest;
   else
      pModelRequest = requestsToSend[0];

   if (!migrateUser)
      sendErrorResponses(requestsToSend, pNewRequest, error);
   else
   {
      LOG_WARNING_MESSAGE("Unable to migrate user's data from file system: " + error.asString());

      // If we can't start rworkspaces for any reason and are migrating, go ahead and use the database instead of returning an error
      sendGetJobsForWorkspacesModel(username,
           boost::bind(handleWorkspaceModelFromDB, pModelRequest->pConnection, username, requestsToSend,
                       pNewRequest, lastMostRecentTime, _1, Success()),
           boost::bind(handleWorkspaceModelFromDB, pModelRequest->pConnection, username, requestsToSend,
                       pNewRequest, lastMostRecentTime, std::vector<rstudio::job_launcher::impls::JobPtr>(), _1));
   }
}


// Takes an old list of requests to respond to along with a new one to handle the case where a single user has issue multiple requests at the same time.
// If lastMostRecentTime <= 0, the response is sent immediately to the new connection. Otherwise, the response will wait until the 30s timeout, or will return as soon as a job status event
// comes in for this user. For efficiency, we'll respond to more than one request with the same result in some cases.
void startModelRefresh(const std::string& username,
                       std::vector<boost::shared_ptr<UserModelRequest>>& requestsToSend,
                       boost::shared_ptr<UserModelRequest> pNewRequest,
                       int64_t lastMostRecentTime,
                       const std::string& reason)
{
   boost::shared_ptr<UserModelRequest> pModelRequest;
   if (pNewRequest)
      pModelRequest = pNewRequest;
   else
      pModelRequest = requestsToSend[0];
   if (pNewRequest)
   {
      if (lastMostRecentTime > 0)
         LOG_DEBUG_MESSAGE("Starting new request - " + reason + " to: " kWorkspacesHomeModel " with last most recent time: " + std::to_string(lastMostRecentTime) + " for: " + pNewRequest->pConnection->request().debugInfo());
      else
         LOG_DEBUG_MESSAGE("Sending new request - " + reason + " to: " kWorkspacesHomeModel " for: " + pNewRequest->pConnection->request().debugInfo());
   }
   else
      LOG_DEBUG_MESSAGE("Refreshing request - " + reason + " for: " + std::to_string(requestsToSend.size()) +
                        " requests to: " kWorkspacesHomeModel " for: " + pModelRequest->pConnection->request().debugInfo());

   boost::shared_ptr<http::AsyncConnection> pConnection;

   using namespace rstudio::server::api;

   bool migrateUser = s_migrationEnabled && !options().sessionUseFileStorage() && s_migratedUsers.find(username) == s_migratedUsers.end();

   if (!options().sessionUseFileStorage() && !migrateUser)
   {
      sendGetJobsForWorkspacesModel(username,
           boost::bind(handleWorkspaceModelFromDB, pModelRequest->pConnection, username, requestsToSend,
                       pNewRequest, lastMostRecentTime, _1, Success()),
           boost::bind(handleWorkspaceModelFromDB, pModelRequest->pConnection, username, requestsToSend,
                       pNewRequest, lastMostRecentTime, std::vector<rstudio::job_launcher::impls::JobPtr>(), _1));
   }
   else
   {
      if (migrateUser)
         s_migratedUsers.insert(username);
      // Using the workspaces/model request here because it processes the job launcher response to update the sessions if
      // necessary. The result is filtered in the handler
      sendGetRequestToWorkspaces(pModelRequest->pConnection, kWorkspacesHomeModel "?timestamp=0", pModelRequest->username,
                                 boost::bind(handleSessionRpcResponse, username, requestsToSend, pNewRequest, lastMostRecentTime, migrateUser, _1),
                                 boost::bind(handleMigrateErrorResponses, username, requestsToSend, pNewRequest, lastMostRecentTime, migrateUser, _1));
   }
}

}

namespace rstudio {
namespace server {
namespace api {

void initializeUserModel(boost::asio::io_context& ioContext)
{
   s_modelTimer = boost::make_shared<boost::asio::system_timer>(ioContext);
   s_modelTimer->expires_after(std::chrono::milliseconds(s_pollInterval.total_milliseconds()));
   s_modelTimer->async_wait(checkForTimeouts);
}

void handleUserJobStatusEvent(const std::string& username)
{
   markRequestsAsStale(username);
   flushUserResponses(username);
}

// The handler for the workspaces/model request
void handleWorkspacesModelRequest(boost::shared_ptr<http::AsyncConnection> pConnection, const std::string& username)
{
   json::Array fields;

   if (pConnection->request().method() != "GET")
   {
      Error error = core::Error(boost::system::errc::invalid_argument,
                                "Invalid request method: " + pConnection->request().method(), ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   std::string timestampStr = pConnection->request().queryParamValue("timestamp");
   int64_t lastMostRecentTime;

   if (!timestampStr.empty())
      lastMostRecentTime = safe_convert::stringTo<int64_t>(timestampStr, 0);
   else
      lastMostRecentTime = 0;

   std::vector<boost::shared_ptr<UserModelRequest>> requestsToSend;
   boost::shared_ptr<UserModelRequest> pNewRequest = createUserModelRequest(pConnection, username, std::string(), fields,
                                                                            true, true, true, true, lastMostRecentTime);
   startModelRefresh(username, requestsToSend, pNewRequest, lastMostRecentTime, "initial refresh with timestamp: " + std::to_string(lastMostRecentTime));
}

// The handler for the /api/get_session request
void handleGetSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   json::JsonRpcRequest request;
   std::string requestBody = ptrConnection->request().body();
   Error error = json::parseJsonRpcRequest(requestBody, &request);
   if (error)
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }
   if (ptrConnection->request().method() != "POST" || request.method != kMethodGetSession)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid request method: " + ptrConnection->request().method() +
                  " " + request.method, ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }
   json::Object params = request.kwparams;

   std::string sessionId;
   std::string username;
   json::Array fields;
   bool includeJobs = false;
   bool includeAllJobs = false;
   bool includeProjects = false;
   bool skipResults = false;
   bool invalid = false;
   if (params.hasMember("session_id"))
   {
      json::Value sessionVal = params["session_id"];
      if (sessionVal.isString())
         sessionId = sessionVal.getString();
      else
         invalid = true;
      if (!isSessionId(sessionId))
         invalid = true;
   }
   // If not set, will use the api token's user
   if (params.hasMember("user"))
   {
      json::Value userVal = params["user"];
      if (userVal.isString())
         username = userVal.getString();
      else
         invalid = true;
   }
   if (params.hasMember("fields"))
   {
      json::Value fieldsVal = params["fields"];
      if (fieldsVal.isArray())
         fields = fieldsVal.getArray();
      else
         invalid = true;
   }
   if (params.hasMember("include_jobs"))
   {
      json::Value includeJobsVal = params["include_jobs"];
      if (includeJobsVal.isBool())
         includeJobs = includeJobsVal.getBool();
      else
         invalid = true;
   }
   if (params.hasMember("include_all_jobs"))
   {
      json::Value includeAllJobsVal = params["include_all_jobs"];
      if (includeAllJobsVal.isBool())
         includeAllJobs = includeAllJobsVal.getBool();
      else
         invalid = true;
   }
   if (params.hasMember("include_projects"))
   {
      json::Value includeProjectsVal = params["include_projects"];
      if (includeProjectsVal.isBool())
         includeProjects = includeProjectsVal.getBool();
      else
         invalid = true;
   }
   if (params.hasMember("skip_results"))
   {
      json::Value skipResultsVal = params["skip_results"];
      if (skipResultsVal.isBool())
         skipResults = skipResultsVal.getBool();
      else
         invalid = true;
   }

   int64_t lastMostRecentTime;

   if (params.hasMember("timestamp"))
   {
      json::Value lastMostRecentVal = params["timestamp"];
      if (lastMostRecentVal.isInt64())
         lastMostRecentTime = lastMostRecentVal.getInt64();
      else
      {
         LOG_DEBUG_MESSAGE("Field timestamp is invalid - expected an integer: " + lastMostRecentVal.writeFormatted());
         invalid = true;
      }
   }
   else
      lastMostRecentTime = 0;

   std::string authUser;
   if (!api::validateRequest(ptrConnection, username, Permission::READ, AccessLevel::USER,
                             false /* impersonate */, true /* allow cookie */, true /* require user */, &authUser))
   {
      ptrConnection->response().setStatusCode(http::status::Unauthorized);
      ptrConnection->writeResponse();
      return;
   }
   username = authUser;

   if (invalid)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid parameters to request - expecting required username, optional session_id and fields array",
                  ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }

   std::vector<boost::shared_ptr<UserModelRequest>> requestsToSend;
   boost::shared_ptr<UserModelRequest> pNewRequest = createUserModelRequest(ptrConnection, username, sessionId, fields,
                                                                            includeJobs, includeAllJobs, includeProjects, skipResults, lastMostRecentTime);
   startModelRefresh(username, requestsToSend, pNewRequest, lastMostRecentTime, "initial refresh with timestamp: " + std::to_string(lastMostRecentTime));
}

} // namespace api
} // namespace server
} // namespace rstudio
