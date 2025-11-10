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

#include <server/auth/api/AuthToken.hpp>
#include <server/auth/api/AuthTokenStore.hpp>

#include <boost/regex.hpp>
#include <boost/asio/deadline_timer.hpp>

#include <core/r_util/RSessionContext.hpp>
#include <session/SessionWorkspaces.hpp>

using namespace rstudio::core;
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

boost::shared_ptr<boost::asio::deadline_timer> s_modelTimer; // One timer responds to all model requests that have expired

static boost::posix_time::milliseconds s_pollInterval(250); // Don't want too many to accumulate since it will batch up traffic to job launcher

static std::chrono::seconds s_waitSeconds(29); // Max wait time for a model request with no changes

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
         // Start a separate rworkspaces request for each user's pending requests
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

   boost::system::error_code errc;
   s_modelTimer->expires_at(boost::posix_time::microsec_clock::universal_time() + s_pollInterval, errc);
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
         LOG_ERROR_MESSAGE("Unable to find user model request to remove");
   }
}

void handleSessionRpcResponse(const std::string& username, std::vector<boost::shared_ptr<UserModelRequest>> pRequestsToSend,
                              boost::shared_ptr<UserModelRequest> pNewRequest, int64_t lastMostRecentTime, const http::Response& response)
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
      if (model.hasMember("userDisplayName"))
         resultObj["userDisplayName"] = model["userDisplayName"];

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

   // Using the workspaces/model request here because it processes the job launcher response to update the sessions if
   // necessary. The result is filtered in the handler
   sendGetRequestToWorkspaces(pModelRequest->pConnection, kWorkspacesHomeModel "?timestamp=0", pModelRequest->username,
                              boost::bind(handleSessionRpcResponse, username, requestsToSend, pNewRequest, lastMostRecentTime, _1),
                              boost::bind(sendErrorResponses, requestsToSend, pNewRequest, _1));

}

}

namespace rstudio {
namespace server {
namespace api {

void initializeUserModel(boost::asio::io_context& ioContext)
{
   s_modelTimer = boost::shared_ptr<boost::asio::deadline_timer>(new boost::asio::deadline_timer(ioContext, s_pollInterval));
   s_modelTimer->async_wait(checkForTimeouts);
}

void handleUserJobStatusEvent(const std::string& username)
{
   markRequestsAsStale(username);
   flushUserResponses(username);
}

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
