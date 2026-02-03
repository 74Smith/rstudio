/*
 * WorkspacesHome.cpp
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

#include "WorkspacesHome.hpp"

#include <shared_core/Error.hpp>
#include <core/PeriodicCommand.hpp>

#include <core/collection/MruList.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <shared_core/json/Json.hpp>
#include <shared_core/system/User.hpp>

#include <core/r_util/RUserData.hpp>

#include <core/SocketRpc.hpp>

#include <session/SessionConstants.hpp>
#include <session/SessionWorkspaces.hpp>

#include <server_core/launcher/LauncherConstants.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

#include "WorkspacesApi.hpp"
#include "WorkspacesServer.hpp"
#include "WorkspacesOptions.hpp"

#include "session-config.h"

#define kLoadBalancerConfig          "load-balancer"

using namespace rstudio::core;
using namespace rstudio::server_core;

namespace rstudio {
namespace session {
namespace workspaces {
namespace home {

std::shared_ptr<r_util::IActiveSessionsStorage> activeSessionsStorage()
{
   using namespace rstudio::core::r_util;
   using namespace rstudio::core::system;

   std::shared_ptr<IActiveSessionsStorage> storage;
   FilePath scratchPath = options().userScratchPath();

   if (options().sessionUseFileStorage())
      storage.reset(new FileActiveSessionsStorage(scratchPath, session::filePathToProjectId(options().userScratchPath(), options().sharedStoragePath())));
   else
   {
      User user;
      Error error = User::getCurrentUser(user);
      if (error)
      {
         LOG_ERROR(error);
         return std::shared_ptr<r_util::IActiveSessionsStorage>();
      }

      storage.reset(new r_util::RpcActiveSessionsStorage(user, scratchPath, r_util::RpcActiveSessionsStorage::getDefaultRpcFunc()));
   }
   return storage;
}

namespace {

json::Object s_lastModelJson;
bool s_lastModelJsonSet = false;


Error initializeMruPath()
{
   FilePath monitoredPath = options().userScratchPath().completePath(kMonitoredPath);

   Error error = monitoredPath.ensureDirectory();
   if (error)
      return error;

   FilePath listPath = monitoredPath.completePath(kListsPath);
   return listPath.ensureDirectory();
}

collection::MruList notebookMru()
{
   FilePath mruPath = options().userScratchPath()
                               .completePath(kMonitoredPath)
                               .completePath(kListsPath)
                               .completePath("notebooks");
   return collection::MruList(mruPath, 10);
}

bool sessionNotExecuting(const json::Value& sessionJsonValue)
{
   const json::Object& sessionJson = sessionJsonValue.getObject();
   bool isExecuting = true;
   Error error = json::readObject(sessionJson, "executing", isExecuting);
   if (error)
      LOG_ERROR(error);
   return !isExecuting;
}

bool isProjectSession(const std::string& projectId,
                      const json::Value& sessionJsonValue)
{
   const json::Object& sessionJson = sessionJsonValue.getObject();
   json::Object::Iterator it = sessionJson.find("project");

   return it != sessionJson.end() &&
          json::isType<std::string>((*it).getValue()) &&
          ((*it).getValue().getString() == projectId);
}

std::string findSessionUrl(const json::Array& sessionsJson,
                           boost::function<bool(const json::Value&)> filter)
{
   // reverse iterate and look for a session that isn't executing
   json::Array::ReverseIterator it = std::find_if(
      sessionsJson.rbegin(),
      sessionsJson.rend(),
      filter);

   if (it != sessionsJson.rend())
   {
      std::string url;
      Error error = json::readObject((*it).getObject(), "url", url);
      if (error)
         LOG_ERROR(error);
      return url;
   }
   else
   {
      return std::string();
   }
}

std::string idleSessionUrl(const json::Array& sessionsJson)
{
   return findSessionUrl(sessionsJson, sessionNotExecuting);
}


std::string newSessionUrl(const std::string& hostPageUrl)
{
   return hostPageUrl + "new_session";
}

bool reuseSessionsForProjectLinks()
{
   return getReuseSessionsForProjectLinks();
}


std::string sessionUrl(const std::string& queryString,
                       const std::string& hostPageUrl,
                       const json::Array& sessionsJson)
{
   // default to new session
   std::string sessionUrl = newSessionUrl(hostPageUrl);

   // if allowed, hijack an idle session
   if (reuseSessionsForProjectLinks())
   {
      std::string idleUrl = idleSessionUrl(sessionsJson);
      if (!idleUrl.empty())
         sessionUrl = idleUrl;
   }

   return sessionUrl + "?" + queryString;
}


std::string projectActionUrl(const std::string& action,
                             const std::string& hostPageUrl,
                             const json::Array& sessionsJson)
{
   return sessionUrl("action=" + action, hostPageUrl, sessionsJson);
}


bool hasProjectId(const std::string& projectId,
                  const json::Value& sharedProjectValueJson)
{
   const json::Object& sharedProjectJson = sharedProjectValueJson.getObject();
   json::Object::Iterator it = sharedProjectJson.find("project_id");

   return it != sharedProjectJson.end() &&
          json::isType<std::string>((*it).getValue()) &&
          ((*it).getValue().getString() == projectId);
}

json::Array filterJobsByUser(const std::string& username, const json::Array& jobs)
{
   json::Array result;
   for (auto it = jobs.begin(); it != jobs.end(); ++it)
   {
      if (((*it).isObject()))
      {
         json::Object job = (*it).getObject();
         if (job.hasMember("user") && job["user"].isString())
         {
            const std::string& jobUser = job["user"].getString();
            if (jobUser == username)
               result.push_back(job);
            else
               LOG_DEBUG_MESSAGE("Filtered job usernames don't match: " + jobUser + " != " + username);
         }
         else
            LOG_DEBUG_MESSAGE("Filtered job - missing 'user' field in jobs result");
      }
   }

   return result;
}

void amendProjectsWithOwner(const json::Array& sharedProjectsJson,
                             json::Array* pProjects)
{
   for (const json::Value& valueJson : *pProjects)
   {
      // get an alias to the project object
      json::Object projectJson = valueJson.getObject();

      // get the id
      std::string id;
      Error error = json::readObject(projectJson, "id", id);
      if (error)
         LOG_ERROR(error);

      // This used to be 'Me' but this will make the new homepage easier
      projectJson["owner"] = core::system::username();

      // see if we can find a shared project with the same id
      json::Array::Iterator it = std::find_if(
                                sharedProjectsJson.begin(),
                                sharedProjectsJson.end(),
                                boost::bind(hasProjectId, id, _1));

      if (it != sharedProjectsJson.end())
      {
         std::string owner;
         Error error = json::readObject((*it).getObject(), "project_owner", owner);
         if (error)
            LOG_ERROR(error);
         projectJson["owner"] = owner;
      }
   }
}

void amendProjectsWithUrl(const std::string& hostPageUrl,
                           const json::Array& sessionsJson,
                           const std::string& projectIdField,
                           json::Array* pObjects)
{
   for (const json::Value& valueJson : *pObjects)
   {
      // get the object
      json::Object projectJson = valueJson.getObject();

      // get project id
      std::string projectId;
      json::readObject(projectJson, projectIdField, projectId);
      if (!projectId.empty())
      {
         // find a session for this project
         std::string projectUrl = findSessionUrl(
             sessionsJson, boost::bind(isProjectSession, projectId, _1));

         // no session found for this project, either hijack one
         // or create a new one
         if (projectUrl.empty())
         {
            projectUrl = sessionUrl("action=switch_project&id=" + projectId,
                                    hostPageUrl,
                                    sessionsJson);
         }

         // set the url
         projectJson["url"] = projectUrl;
      }

      // not associated with a project (unexpected)
      else
         LOG_WARNING_MESSAGE("Encountered object without project context: " + projectJson.write());
   }
}


void amendRecentlyPublishedWithUrl(const std::string& hostPageUrl,
                                    const json::Array& sessionsJson,
                                    json::Array* pRecentlyPublished)
{
   for (const json::Value& valueJson : *pRecentlyPublished)
   {
      // get the object
      json::Object publishedJson = valueJson.getObject();

      // determine edit url
      std::string editUrl;

      // see if there is a project associated with this published item
      std::string projectId;
      json::readObject(publishedJson, "projectId", projectId);
      if (!projectId.empty())
      {
         // find a session for this project
         editUrl = findSessionUrl(
             sessionsJson, boost::bind(isProjectSession, projectId, _1));

         // no session found for this project, either hijack one
         // or create a new one
         if (editUrl.empty())
         {
            editUrl = sessionUrl("action=switch_project&id=" + projectId,
                                        hostPageUrl,
                                        sessionsJson);
         }
      }
      // no project, open using the most recently used session (create
      // a new session if necessary)
      else
      {
         if (sessionsJson.getSize() > 0)
         {
            Error error = json::readObject(sessionsJson[0].getObject(),
                                           "url",
                                           editUrl);
            if (error)
               LOG_ERROR(error);
         }
         else
         {
            editUrl = newSessionUrl(hostPageUrl);
         }
      }

      // we've got an edit session url, now pass "edit_published" to it
      std::string appPath;
      Error error = json::readObject(publishedJson, "appPath", appPath);
      if (error)
         LOG_ERROR(error);
      if (boost::algorithm::contains(editUrl, "?"))
         editUrl += "&";
      else
         editUrl += "?";
      editUrl += ("edit_published=" + http::util::urlEncode(appPath));

      // assign the url
      publishedJson["edit_url"] = editUrl;
   }
}

class ModelRequestManager : boost::noncopyable
{
private:
   friend ModelRequestManager& modelRequestManager();
   ModelRequestManager()
      : lastUpdate_(0),
        timer_(boost::asio::system_timer(workspaces::server().ioContext()))
   {
      // monitor filesystem changes (any changes force fulfillment of all
      // pending requests)
      using namespace boost;
      api::monitorChanges(
         bind(&ModelRequestManager::onModelFilesChanged, this, _1)
      );

      // Listen for change events from the api to refresh the model
      api::sessionEvents().onSessionChanged.connect(boost::bind(&ModelRequestManager::invalidateModel, this));
   }

   int getDelayForResponse(boost::shared_ptr<http::AsyncConnection> pConnection)
   {
      // get the timestamp sent from the client
      double timestamp = pConnection->request()
                              .queryParamValue<double>("timestamp", 0);
      int delay = pConnection->request()
                              .queryParamValue<int>("delay", 30);
      if (delay < 0 || delay > 30)
         delay = 30;

      // Note - timestamp is based on the client's clock and so may not be reliable
      // when compared against lastUpdate so assuming 30s from now unless delay
      // is provided.
      if (timestamp == 0           || // client's first request
          lastUpdate_ == 0         || // server's first request
          needsImmediateRefresh_)     // an event came in in between requests
         delay = 0;

      return delay;
   }

   boost::posix_time::ptime getFulfillTime(int delay)
   {
      if (delay == 0)
         return boost::posix_time::min_date_time;
      return
         boost::posix_time::microsec_clock::universal_time() +
         boost::posix_time::seconds(delay);
   }

public:

   void handleRequest(boost::shared_ptr<http::AsyncConnection> pConnection)
   {
      int delay = getDelayForResponse(pConnection);

      if (delay == 0)
      {
         LOG_DEBUG_MESSAGE("Queuing immediate model refresh: " + pConnection->request().debugInfo() + " - " + pConnection->request().queryString());
         queueRequest(pConnection);
         return;
      }

      // otherwise establish a time to fulfill requests if one isn't already
      // established (fulfill requests in 30 seconds if no changes in the
      // filesystem occur in the meantime -- this is our "long poll" time)
      const boost::posix_time::ptime after = getFulfillTime(delay);

      LOG_DEBUG_MESSAGE("Queuing delayed model refresh: " + pConnection->request().debugInfo() + " - " + pConnection->request().queryString());
      queueRequest(pConnection, after);
   }

private:

   // if any of the underlying files change then fulfill all pending requests
   void onModelFilesChanged(const std::vector<api::ChangeType>&)
   {
      if (server().stopping())
      {
         return;
      }

      // Certain file changes to the active session state need to trigger an model
      // update - such as 'running', 'activity_state', projects opened etc.
      // Note that the polling interval for model file updates is 200ms, so a
      // 200ms delay here will ensure we don't see the model in an intermediate state
      const boost::posix_time::ptime after =
         boost::posix_time::microsec_clock::universal_time() +
         boost::posix_time::milliseconds(200);

      std::lock_guard<std::mutex> guard(mutex_);

      // passing modelChanged = true here to avoid a 30s wait if we are processing a model update now
      scheduleRequestsAfter(guard, after, true);
   }


   void invalidateModel()
   {
      if (server().stopping())
      {
         return;
      }
      fulfillRequestsNow();
   }

   void fulfillRequestsNow()
   {
      std::lock_guard<std::mutex> guard(mutex_);
      // like above in onModelFilesChanged, passing modelChanged = true
      scheduleRequestsAfter(guard, boost::posix_time::min_date_time, true);
   }

   // Accessing the deadline timer is not thread-safe, so this method must be
   // called inside a lock.
   void scheduleRequestsAfter(const std::lock_guard<std::mutex>& guard,
                              const boost::posix_time::ptime& expiry,
                              const bool modelChanged)
   {
      if (expiry != boost::posix_time::min_date_time)
      {
         // Check if we've already got something scheduled in the near future.
         if (timerIsScheduled_ && (refreshTime_ < expiry || (refreshTime_ - expiry < boost::posix_time::seconds(1))))
         {
            LOG_DEBUG_MESSAGE("Not resetting the timer - existing timer is set");
            return;
         }
      }

      if (server().stopping())
      {
         return;
      }

      // Convert expiry time to something system_timer can accept
      std::time_t tt = boost::posix_time::to_time_t(expiry);
      auto tp = std::chrono::system_clock::from_time_t(tt);

      if (timerIsScheduled_ && expiry != boost::posix_time::min_date_time)
         LOG_DEBUG_MESSAGE("Resetting model refresh timer - current wait scheduled for: " + std::to_string(boost::posix_time::time_duration(refreshTime_ - expiry).total_seconds()) + " secs");

      timerIsScheduled_ = true;
      refreshTime_ = expiry;
      timer_.expires_at(tp); // Sends operation_aborted to existing handlers.
      timer_.async_wait([=](const boost::system::error_code& error)
      {
         timerIsScheduled_ = false;
         if (error == boost::asio::error::operation_aborted)
            return;

         fulfillRequests(modelChanged);
      });
   }

   void fulfillRequests(bool modelChanged)
   {
      {
         // Only start one fulfillment at a time.
         std::lock_guard<std::mutex> guard(mutex_);
         if (flushInProgress_ || pendingRequests_.empty() || !requestsInProcess_.empty())
         {
            if (modelChanged)
            {
               // When there's a request in progress, or the homepage has no open poll request,
               // there's no guarantee it picked up the change that caused this request.
               // Setting this flag causes another immediate poll when the current one completes.
               needsImmediateRefresh_ = true;
            }
            return;
         }

         // Move pendingRequests to requestsInProcess and clear out pendingRequests
         requestsInProcess_.swap(pendingRequests_);
         flushInProgress_ = true;
         needsImmediateRefresh_ = false;
      }

      if (server().stopping())
      {
         return;
      }

      // We can safely assume that there is at least one pending request at this
      // point.

      // get username and hostPageUrl
      const http::Request& request = requestsInProcess_[0]->request();
      // Use the system username here, not the display username since that's what's returned in the job metadata
      std::string username = core::system::username();
      std::string hostPageUrl = request.headerValue("referer");

      // get the model
      json::Object modelJson = readModel(username, hostPageUrl);

      // fulfill all pending requests then clear them
      if (options().launcherSessionsEnabled() || options().launcherJobsEnabled())
      {
         LOG_DEBUG_MESSAGE("Requesting jobs from job launcher for: " + username + " for home page: " + hostPageUrl);

         // Request the list of jobs from Launcher once (regardless of the
         // number of connections) and then write an enriched model into all
         // pending requests.

         auto handler = [=](const http::Response& response) {
            // Add Launcher-related information to the model and write the
            // result into each response.
            json::Object enriched = amendModelJson(username, modelJson,
                                                   hostPageUrl, response);
            flushRequestsInProcess(enriched);
         };
         auto onError = [=](Error error) {
            // Affix the Launcher error to the model and write the result into
            // each response.
            json::Object enriched = modelJson;
            enriched["jobs_error"] = error.getSummary();
            flushRequestsInProcess(enriched);
         };

         json::Object params;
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
         params["fields"] = json::toJsonArray(fields);

         server_core::sessions::sendMethodToLocalServer(
            requestsInProcess_[0]->ioContext(),
            "job_launcher_rpc/get_jobs",
            params,
            options().rpcSharedSecret(),
            handler,
            onError);
      }
      else
      {
         // when not using the launcher, use the model as-is
         flushRequestsInProcess(modelJson);
      }
   }

   std::string getJsonString(const json::Object &obj, std::string key)
   {
      std::string res;
      if (json::readObject(obj, key, res))
         return std::string();
      return res;
   }

   bool getJsonBool(const json::Object &obj, std::string key)
   {
      bool res;
      if (json::readObject(obj, key, res))
         return false;
      return res;
   }

   void logModelJsonDebug(const json::Object &modelJson)
   {
      if (!log::isLogLevel(log::LogLevel::DEBUG_LEVEL))
         return;

      std::lock_guard<std::mutex> guard(debugMutex_);
      if (!s_lastModelJsonSet)
      {
         LOG_DEBUG_MESSAGE("Returning initial homepage model: " + modelJson.writeFormatted());
         s_lastModelJsonSet = true;
      }
      else
      {
         bool anyChanges = false;

         auto curJobsIt = modelJson.find("jobs");
         auto lastJobsIt = s_lastModelJson.find("jobs");
         if (curJobsIt == modelJson.end())
            LOG_DEBUG_MESSAGE("Missing jobs in new homepage model");
         else if (lastJobsIt == modelJson.end())
            LOG_DEBUG_MESSAGE("Missing jobs in previous homepage model");
         else
         {
            const json::Array& curJobs = (*curJobsIt).getValue().getArray();
            const json::Array& lastJobs = (*lastJobsIt).getValue().getArray();
            for (size_t i = 0; i < curJobs.getSize(); i++)
            {
               const json::Object& curJob = curJobs[i].getObject();
               bool found = false;
               for (size_t j = 0; j < lastJobs.getSize(); j++)
               {
                  const json::Object& lastJob = lastJobs[j].getObject();

                  const std::string id = getJsonString(lastJob, "id");
                  if (id == getJsonString(curJob, "id"))
                  {
                     found = true;
                     std::string lastStatus = getJsonString(lastJob, "status");
                     std::string curStatus = getJsonString(curJob, "status");

                     if (lastStatus != curStatus)
                     {
                        LOG_DEBUG_MESSAGE("Homepage model job status changed from: " + lastStatus + " to: " + curStatus + " for job: " + id);
                        anyChanges = true;
                     }
                     break;
                  }
               }
               if (!found)
               {
                  LOG_DEBUG_MESSAGE("Homepage model returning new job: " + curJob.writeFormatted());
               }
            }
         }
         auto curSessionsIt = modelJson.find("sessions");
         auto lastSessionsIt = s_lastModelJson.find("sessions");
         int numSessions = 0;
         if (curSessionsIt == modelJson.end())
            LOG_DEBUG_MESSAGE("New homepage model missing sessions");
         else if (lastSessionsIt == s_lastModelJson.end())
            LOG_DEBUG_MESSAGE("Last homepage model missing sessions");
         else
         {
            const json::Array& curSessions = (*curSessionsIt).getValue().getArray();
            const json::Array& lastSessions = (*lastSessionsIt).getValue().getArray();;
            for (size_t i = 0; i < curSessions.getSize(); i++)
            {
               const json::Object &curSession = curSessions[i].getObject();
               bool found = false;
               numSessions = curSessions.getSize();
               for (size_t j = 0; j < lastSessions.getSize(); j++)
               {
                  const json::Object &lastSession = lastSessions[j].getObject();

                  const std::string id = getJsonString(lastSession, "id");

                  if (id == getJsonString(curSession, "id"))
                  {
                     found = true;
                     bool lastRunning = getJsonBool(lastSession, "running");
                     bool curRunning = getJsonBool(curSession, "running");
                     if (lastRunning != curRunning)
                     {
                        LOG_DEBUG_MESSAGE("Homepage model session running: " + std::to_string(lastRunning) + " to: " + std::to_string(curRunning) + " for session: " + id);
                        anyChanges = true;
                     }
                     bool lastExecuting = getJsonBool(lastSession, "executing");
                     bool curExecuting = getJsonBool(curSession, "executing");
                     if (lastExecuting != curExecuting)
                     {
                        LOG_DEBUG_MESSAGE("Homepage model session executing: " + std::to_string(lastExecuting) + " to: " + std::to_string(curExecuting) + " for id: " + id);
                        anyChanges = true;
                     }
                     std::string lastStatus = getJsonString(lastSession, "activity_state");
                     std::string curStatus = getJsonString(curSession, "activity_state");
                     if (lastStatus != curStatus)
                     {
                        LOG_DEBUG_MESSAGE("Homepage model activityState changed from: " + lastStatus + " to: " + curStatus + " for session: " + id);
                        anyChanges = true;
                     }
                     break;
                  }
               }
               if (!found)
               {
                  LOG_DEBUG_MESSAGE("Homepage model returning new session: " + curSession.writeFormatted());
               }
            }
         }
         if (!anyChanges)
         {
            LOG_DEBUG_MESSAGE("Returning homepage model with: " + std::to_string(numSessions) + " sessions, no detected changes");
         }
      }
      s_lastModelJson = modelJson;
   }

   void queueRequest(boost::shared_ptr<http::AsyncConnection> pConnection,
      const boost::posix_time::ptime& after = boost::posix_time::min_date_time)
   {
      if (server().stopping())
         return;
      std::lock_guard<std::mutex> guard(mutex_);
      pendingRequests_.push_back(pConnection);
      // passing modelChanged=false to not trigger an extra immediate refresh if one is in progress
      scheduleRequestsAfter(guard, after, false);
   }

   void flushRequestsInProcess(json::Object modelJson)
   {
      if (server().stopping())
         return;

      logModelJsonDebug(modelJson);

      // Stamp the model with a timestamp right before we write it out. This
      // minimizes the window for "stale" requests (those with a timestamp
      // behind the latest on the server side).
      double timestamp = date_time::millisecondsSinceEpoch();
      lastUpdate_ = timestamp;
      modelJson["timestamp"] = timestamp;

      const std::string str = modelJson.write();

      // Respond to any requests received when this operation started
      std::lock_guard<std::mutex> guard(mutex_);
      for (const auto& conn : requestsInProcess_) {
         conn->response().setNoCacheHeaders();
         conn->response().setContentType("application/json");
         conn->response().setBody(str);
         conn->writeResponse();
      }
      requestsInProcess_.clear();
      flushInProgress_ = false;

      // Schedule any pendingRequests that arrived after this refresh started
      // or account for any sessionEvents().onChanged handlers that might have fired
      // while this refresh was in progress.
      bool needsFulfill = needsImmediateRefresh_;
      needsImmediateRefresh_ = false;
      int delay = needsFulfill ? 0 : 30;
      int pendingRequestDelay = -1;
      for (const auto& conn : pendingRequests_) {
         needsFulfill = true;
         int nextDelay = getDelayForResponse(conn);
         if (nextDelay < delay)
         {
            pendingRequestDelay = nextDelay;
            delay = nextDelay;
         }
      }
      if (needsFulfill)
      {
         LOG_DEBUG_MESSAGE("Scheduling another model update in: " + std::to_string(delay) + "s with: " + std::to_string(pendingRequests_.size()) +
                           " pending requests - request delay: " + std::to_string(pendingRequestDelay));
         boost::posix_time::ptime scheduleTime = getFulfillTime(delay);
         // passing modelChanged=false to not trigger an extra immediate refresh if one is in progress
         scheduleRequestsAfter(guard, scheduleTime, false);
      }
   }

   json::Object amendModelJson(const std::string& username,
                               const json::Object& modelJson,
                               const std::string& hostPageUrl,
                               const http::Response& response)
   {
      json::Value rpcResult;

      // Clone the model (as it's immutable to us)
      json::Object result = modelJson;
      if (!rpcResult.parse(response.body()) && rpcResult.isObject())
      {
         json::Object obj = rpcResult.getObject();
         auto it = obj.find("jobs");

         if (it != obj.end())
         {
            json::Value jobsValue = (*it).getValue();

            json::Array filteredJobs;
            if (jobsValue.isArray())
               filteredJobs = filterJobsByUser(username, jobsValue.getArray());

            result["jobs"] = filteredJobs;

            // Now that we have the launcher result, use the jobs along with the session metadata to build the model
            json::Array sessionsJson = api::getActiveLauncherSessions(hostPageUrl, filteredJobs);
            result["sessions"] = sessionsJson;
            updateRemainingSessions(result, sessionsJson);
            updateActionURLs(result, hostPageUrl, sessionsJson);

            json::Array recentlyPublishedJson;
            // Get a maximum of 15 recently published URLs from the rsconnect history
            Error error = api::getRecentlyPublished(15, &recentlyPublishedJson);
            if (error)
               LOG_ERROR(error);
            amendRecentlyPublishedWithUrl(hostPageUrl,
                                          sessionsJson,
                                          &recentlyPublishedJson);
            result["recently_published"] = recentlyPublishedJson;

            LOG_DEBUG_MESSAGE("Updating saved model that has " +
                              std::to_string(static_cast<int>(result["sessions"].getArray().getSize())) + " sessions " +
                              std::to_string(result["jobs"].getArray().getSize()) + " jobs from launcher get_jobs result with " +
                              std::to_string(filteredJobs.getSize()) + " jobs");
         }
         else
         {
            result["jobs_error"] = rpcResult;
         }

      }
      else
      {
         json::Object error;
         error["code"] = json::errc::ParseError;
         error["message"] = "Could not parse job list: " + response.body();
         error["error"] = json::Value();
         result["jobs_error"] = error;

         LOG_ERROR_MESSAGE("Error parsing get_job result from launcher: " + response.body() + " error: " + error.writeFormatted());
      }

      return result;
   }

   void updateRemainingSessions(json::Object& modelJson, json::Array& sessionsJson)
   {
      if (options().sessionLimit() > 0)
      {
         modelJson["remaining_sessions"] = options().sessionLimit() - static_cast<int>(sessionsJson.getSize());
      }
      else
      {
         modelJson["remaining_sessions"] = INT_MAX;
      }

   }

   void updateActionURLs(json::Object& modelJson, std::string hostPageUrl, json::Array& sessionsJson)
   {
      // action urls
      modelJson["new_session_url"] = newSessionUrl(hostPageUrl);
      modelJson["new_project_url"] = projectActionUrl("new_project",
                                                      hostPageUrl,
                                                      sessionsJson);
      modelJson["open_project_url"] = projectActionUrl("open_project",
                                                       hostPageUrl,
                                                       sessionsJson);
   }

   json::Object readModel(const std::string& username,
                          const std::string& hostPageUrl)
   {
      // object to return
      json::Object modelJson;

      // username and sign-out link
      modelJson["username"] = username;

      // actual system username - not mappable sometimes due to loss of information
      // in the proxy auth flow
      core::system::User user;
      core::system::User::getUserFromIdentifier(core::system::effectiveUserId(), user);
      modelJson["systemUsername"] = user.getUsername();

      const std::string display = user.getRealName();
      if (!display.empty())
      {
         modelJson["userDisplayName"] = display;
      }

      json::Array sessionsJson;

      // When launcher sessions are enabled, we'll compute the sessions list when we have the jobs later
      if (!options().launcherSessionsEnabled())
      {
         // active sessions
         sessionsJson = api::getActiveSessions(hostPageUrl);
         modelJson["sessions"] = sessionsJson;

         updateRemainingSessions(modelJson, sessionsJson);
         updateActionURLs(modelJson, hostPageUrl, sessionsJson);
      }


      // shared projects
      json::Array sharedProjectsJson;
      Error error = api::getSharedProjects(&sharedProjectsJson);
      if (error)
         LOG_ERROR(error);
      if (!options().launcherSessionsEnabled())
      {
         amendProjectsWithUrl(hostPageUrl,
                               sessionsJson,
                               "project_id",
                               &sharedProjectsJson);
      }
      modelJson["shared_projects"] = sharedProjectsJson;

      // recent projects
      json::Array projectsJson;
      error = api::getRecentProjects(&projectsJson);
      if (error)
         LOG_ERROR(error);
      if (!options().launcherSessionsEnabled())
      {
         amendProjectsWithUrl(hostPageUrl,
                               sessionsJson,
                               "id",
                               &projectsJson);
      }
      amendProjectsWithOwner(sharedProjectsJson, &projectsJson);

      api::addPwbRecentProjects(&projectsJson);

      modelJson["projects"] = projectsJson;

      // recent Jupyter notebooks
      json::Array notebooksJson;
      collection::MruList notebookMruList = notebookMru();
      error = notebookMruList.initialize();
      if (error)
         LOG_ERROR(error);
      for (const std::string& notebook : notebookMruList.contents())
      {
         FilePath notebookPath = options().userHomePath().completePath(notebook);

         // if the notebook no longer exists, don't include it in the model
         if (!notebookPath.exists())
            continue;

         FilePath notebookDir = notebookPath.getParent();
         std::string aliasedDir = FilePath::createAliasedPath(notebookDir, options().userHomePath());

         json::Object notebookJson;
         notebookJson["name"] = notebookPath.getFilename();
         notebookJson["path"] = aliasedDir;
         notebookJson["last_used"] = static_cast<double>(notebookPath.getLastWriteTime()) * 1000.0;

         notebooksJson.push_back(notebookJson);
      }
      modelJson["notebooks"] = notebooksJson;

      if (!options().launcherSessionsEnabled())
      {
         json::Array recentlyPublishedJson;
         // Get a maximum of 15 recently published URLs from the rsconnect history
         error = api::getRecentlyPublished(15, &recentlyPublishedJson);
         if (error)
            LOG_ERROR(error);
         amendRecentlyPublishedWithUrl(hostPageUrl,
                                       sessionsJson,
                                       &recentlyPublishedJson);
         modelJson["recently_published"] = recentlyPublishedJson;
      }

      // whether or not we use the launcher to create sessions
      modelJson["launcher_sessions"] = options().launcherSessionsEnabled();

      // job information; empty for now (we will inject it asynchronously later)
      modelJson["jobs"] = json::Array();
      modelJson["jobs_error"] = json::Value();

      // build info
      modelJson["version"] = RSTUDIO_VERSION;
      modelJson["commit"] = RSTUDIO_GIT_COMMIT;
      modelJson["build"] = RSTUDIO_BUILD_ID;
      modelJson["release_name"] = RSTUDIO_RELEASE_NAME;
      modelJson["copyright_year"] = RSTUDIO_COPYRIGHT_YEAR;
#ifdef NDEBUG
      modelJson["debug_build"] = false;
#else
      modelJson["debug_build"] = true;
#endif

      // ID for empty projects and workspaces
      modelJson["empty_project_id"] = kProjectNoneId;
      modelJson["workspaces_project_id"] = kWorkspacesId;

      // available workbenches
      json::Array workbenches;
      if (options().rstudioProEnabled())
         workbenches.push_back(json::Value(kWorkbenchRStudio));

      if (options().jupyterLabsEnabled())
         workbenches.push_back(json::Value(kWorkbenchJupyterLab));

      if (options().jupyterNotebooksEnabled())
         workbenches.push_back(json::Value(kWorkbenchJupyterNotebook));

      json::Object workbenchTimeouts;
      if (options().vscodeEnabled())
      {
         workbenches.push_back(json::Value(kWorkbenchVSCode));
         if (!options().clearVSCodeDbOnLogout())
            modelJson["clear_vscode_db_on_logout"] = false;
         workbenchTimeouts[kWorkbenchVSCode] = options().vscodeSessionTimeoutKillHours();
      }

      if (options().positronEnabled())
      {
         workbenches.push_back(json::Value(kWorkbenchPositron));
         if (!options().clearPositronDbOnLogout())
            modelJson["clear_positron_db_on_logout"] = false;
         workbenchTimeouts[kWorkbenchPositron] = options().positronSessionTimeoutKillHours();
      }

      modelJson["workbenches"] = workbenches;
      modelJson["workbench_session_timeout_kill_hours"] = workbenchTimeouts;

      modelJson["user_limit_status"] = options().userLimitStatus();

      return modelJson;
   }

private:
   std::atomic<double> lastUpdate_;
   std::vector<boost::shared_ptr<http::AsyncConnection> > pendingRequests_;
   std::vector<boost::shared_ptr<http::AsyncConnection> > requestsInProcess_;
   // Used to coordinate incoming requests and model refreshes including access to these fields:
   //      pendingRequests, requestsInProcess, flushInProgress, needsImmediateRefresh
   std::mutex mutex_;
   bool flushInProgress_;
   bool needsImmediateRefresh_;
   bool timerIsScheduled_;
   boost::posix_time::ptime refreshTime_;
   boost::asio::system_timer timer_;

   // Used when debug logging to prevent two update model requests from running at the same time
   std::mutex debugMutex_;
};

ModelRequestManager& modelRequestManager()
{
   static ModelRequestManager instance;
   return instance;
}

bool shouldSendDistributedEvent()
{
   // session control events like quit are distributed when load balancing, without the job launcher,
   // so that rworkspaces on one node can control sessions on another
   return !core::system::getenv(kRStudioSessionRoute).empty() &&
          !options().launcherSessionsEnabled();
}

} // anonymous namespace


void modelRequestHandler(
         boost::shared_ptr<http::AsyncConnection> pConnection)
{
   modelRequestManager().handleRequest(pConnection);
}

void handleEvent(const DistributedEvent& event,
                 boost::shared_ptr<http::AsyncConnection> pConnection)
{
   switch (event.type())
   {
   case DistEvtShutdownSessions:
   case DistEvtKillSessions:
   {
      const json::Object& data = event.data();

      std::string sessionIds;
      std::string username;
      Error error = json::readObject(data,
                                     "sessionIds", sessionIds,
                                     "username", username);
      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      std::vector<std::string> sessionsToShutdown;
      boost::split(sessionsToShutdown, sessionIds, boost::is_any_of(","));

      error = api::performOperationOnSessions(sessionsToShutdown,
                                              event.type() == DistEvtShutdownSessions ? api::Shutdown : api::Kill,
                                              username, pConnection);

      if (error)
         LOG_ERROR(error);

      break;
   }

   default:
      break;
   }
}

void newSessionRequestHandler(
         const http::Request& request, core::http::Response* pResponse)
{
   // get the host page url
   std::string hostPageUrl = request.headerValue("referer");
   if (hostPageUrl.empty())
   {
      // if the Referer is empty, it's possible this request is coming from RDP->RSP
      // in that case, QT does not allow setting of the Referer header, so we have to
      // fall back on a different header value
      hostPageUrl = request.headerValue("RS-WORKSPACES-URL");
   }

   // allocate the new session
   std::string newSessionURL;
   core::Error error = api::createNewSession(hostPageUrl,
                                             kProjectNoneId,
                                             "~",
                                             json::Value(),
                                             "RStudio",
                                             std::string(),
                                             std::string(),
                                             std::string(),
                                             &newSessionURL,
                                             nullptr,
                                             nullptr);
   if (error)
   {
      pResponse->setError(error);
      return;
   }

   // redirect to the new session (forwarding query parameters)
   if (request.queryParams().size() > 0)
   {
      std::string queryString;
      http::util::buildQueryString(request.queryParams(), &queryString);
      newSessionURL += "?" + queryString;
   }

   pResponse->setHeader("Location", newSessionURL);
   pResponse->setHeader(kRStudioNoTransformRedirect, "1");
   pResponse->setError(http::status::MovedTemporarily, newSessionURL);
}

void newSessionUrlRequestHandler(
         const http::Request& request, core::http::Response* pResponse)
{
   json::Value body;

   // get the host page url
   std::string hostPageUrl = request.headerValue("referer");

   // default to creating a new empty session in the home directory
   std::string projectId;
   std::string workingDir("~");
   std::string workbench("rstudio");
   std::string path, name, workspace;
   json::Value launchParams;

   // read session creation parameters if present
   json::Value params;
   if (!params.parse(request.body()) && params.isObject())
   {
      // we'll use defaults if empty, but if parameters are present, enforce that they're what we
      // expect
      const json::Object& paramObj = params.getObject();
      Error error = json::readObject(paramObj, "working_directory", workingDir);

      if (!error)
         error = json::getOptionalParam(paramObj, "project_id", std::string(), &projectId);
      if (error)
      {
         pResponse->setError(error);
         return;
      }

      // read launch parameters if present
      auto it = paramObj.find("launch_parameters");
      if (it != paramObj.end())
      {
         launchParams = (*it).getValue();
      }

      // determine workbench type (defaulting to R session)
      it = paramObj.find("workbench");
      if (it != paramObj.end())
      {
         workbench = (*it).getValue().getString();
      }

      error = json::getOptionalParam(paramObj, "path", std::string(), &path);
      if (error)
      {
         pResponse->setError(error);
         return;
      }

      error = json::getOptionalParam(paramObj, "name", std::string(), &name);
      if (error)
      {
         pResponse->setError(error);
         return;
      }
      bool use_prefix;
      error = json::getOptionalParam(paramObj, "use_prefix", true, &use_prefix);
      if (error)
      {
         pResponse->setError(error);
         return;
      }
      if (!use_prefix) // Ignore the referer header when this comes from the api
         hostPageUrl = std::string();

      error = json::getOptionalParam(paramObj, "workspace", std::string(), &workspace);
      if (error)
      {
         showErrorPage(error, request, *pResponse);
         return;
      }
   }

   LOG_DEBUG_MESSAGE("Received new session request with: " + workingDir + " project_id: " + projectId + " workbench: " + workbench);

   // allocate the new session
   std::string newSessionURL;
   std::string newSessionId;
   std::string newSessionProjectId;
   core::Error error = api::createNewSession(hostPageUrl, projectId,
         workingDir, launchParams, workbench, path, name, workspace, &newSessionURL, &newSessionId, &newSessionProjectId);
   if (error)
   {
      pResponse->setError(error);
      return;
   }

   LOG_DEBUG_MESSAGE("New session url: " + newSessionURL + " from: " + request.debugInfo() + " in process: " + std::to_string(::getpid()));

   // append any query parameters to the URL
   if (request.queryParams().size() > 0)
   {
      std::string queryString;
      http::util::buildQueryString(request.queryParams(), &queryString);
      newSessionURL += "?" + queryString;
   }

   // create result object
   json::Object result;
   result["url"] = newSessionURL;
   result["id"] = newSessionId;
   result["project_id"] = newSessionProjectId;

   // return the new URL and ID
   pResponse->setNoCacheHeaders();
   pResponse->setContentType("application/json");
   std::stringstream str;
   result.write(str);
   pResponse->setBody(str);
}

void setSessionLabelRequestHandler(const core::http::Request& request, core::http::Response* pResponse)
{
   if (request.queryParams().size() <= 0)
   {
      // if there are no sessions to relabel, return an error
      pResponse->setError(http::status::BadRequest, "No sessions specified");
      return;
   }

   // get the sessions to relabel
   std::string sessionId = request.queryParamValue("sessionId");

   // read params
   std::string label;
   json::Value params;
   if (!params.parse(request.body()) && params.isObject())
   {
      Error error = json::readObject(params.getObject(), "label", label);
      if (error)
      {
         LOG_ERROR(error);
         pResponse->setError(error);
         return;
      }
   }

   r_util::ActiveSessions sessions(activeSessionsStorage(), options().userScratchPath());
   boost::shared_ptr<r_util::ActiveSession> pSession = sessions.get(sessionId);
   pSession->setLabel(label);
   pResponse->setStatusCode(http::status::Ok);
}

void deleteSessionDirRequestHandler(
         const http::Request& request, core::http::Response* pResponse)
{
   std::string sessionId;

   // read params
   json::Value params;
   if (!params.parse(request.body()) && params.isObject())
   {
      Error error = json::readObject(params.getObject(), "session_id", sessionId);
      if (error)
      {
         LOG_ERROR(error);
         pResponse->setError(error);
         return;
      }
   }

   // delete session directory
   r_util::ActiveSessions sessions(activeSessionsStorage(), options().userScratchPath());
   boost::shared_ptr<r_util::ActiveSession> pSession = sessions.get(sessionId);

   LOG_DEBUG_MESSAGE("Delete session request: " + sessionId);

   Error error = pSession->destroy();
   if (error)
   {
      LOG_ERROR(error);
      pResponse->setError(error);
      return;
   }

   pResponse->setStatusCode(http::status::Ok);
}

void writeNotebookPathHandler(
         const core::http::Request& request, core::http::Response* pResponse)
{
   std::string notebookPath = request.queryParamValue("path");

   collection::MruList notebookMruList = notebookMru();
   Error error = notebookMruList.initialize();
   if (error)
   {
      LOG_ERROR(error);
      pResponse->setError(error);
      return;
   }

   notebookMruList.prepend(notebookPath);
   pResponse->setStatusCode(http::status::Ok);
}

void shutdownSessionsRequestHandler(
         boost::shared_ptr<http::AsyncConnection> pConnection)
{
   const core::http::Request& request = pConnection->request();
   core::http::Response& response = pConnection->response();

   if (request.queryParams().size() <= 0)
   {
      // if there are no sessions to be shutdown, return an error
      response.setError(http::status::BadRequest, "No sessions specified");
      pConnection->writeResponse();
      return;
   }

   // get the sessions to shutdown
   std::string sessionIds = request.queryParamValue("sessionIds");

   // get the current user's system username, not the display username from the request since this is used in getUserFromIdentifier later
   std::string username = core::system::username();

   if (shouldSendDistributedEvent())
   {
      json::Object data;
      data["sessionIds"] = sessionIds;
      data["username"] = username;
      DistributedEvent event(DistEvtShutdownSessions, data, kDistEvtTargetWorkspacesOp);
      distributed_events::emitDistributedEvent(kDistEvtTargetWorkspacesOp, kDistEvtTargetWorkspacesOp, event);
   }

   // build a vector of session ids to shutdown
   std::vector<std::string> sessionsToShutdown;
   boost::split(sessionsToShutdown, sessionIds, boost::is_any_of(","));

   // perform the session(s) shutdown
   Error error = api::performOperationOnSessions(sessionsToShutdown, api::Shutdown, username, pConnection);
   if (error)
   {
      response.setError(error);
   }
   else
   {
      response.setStatusCode(http::status::Ok);
   }

   pConnection->writeResponse();
}

void killSessionsRequestHandler(boost::shared_ptr<http::AsyncConnection> pConnection)
{
   const core::http::Request& request = pConnection->request();
   core::http::Response& response = pConnection->response();

   if (request.queryParams().size() <= 0)
   {
      // if there are no sessions to be killed, return an error
      response.setError(http::status::BadRequest, "No sessions specified");
      pConnection->writeResponse();
      return;
   }

   // get the sessions to kill
   std::string sessionIds = request.queryParamValue("sessionIds");

   // get the current user's system username, not the display username from the request since this is used in getUserFromIdentifier later
   std::string username = core::system::username();

   if (shouldSendDistributedEvent())
   {
      json::Object data;
      data["sessionIds"] = sessionIds;
      data["username"] = username;
      DistributedEvent event(DistEvtKillSessions, data, kDistEvtTargetWorkspacesOp);
      distributed_events::emitDistributedEvent(kDistEvtTargetWorkspacesOp, kDistEvtTargetWorkspacesOp, event);
   }

   // build a vector of session ids to kill
   std::vector<std::string> sessionsToKill;
   boost::split(sessionsToKill, sessionIds, boost::is_any_of(","));

   // perform the session(s) kill
   Error error = api::performOperationOnSessions(sessionsToKill, api::Kill, username, pConnection);
   if (error)
   {
      response.setError(error);
   }
   else
   {
      response.setStatusCode(http::status::Ok);
   }

   pConnection->writeResponse();
}

void suspendSessionsRequestHandler(boost::shared_ptr<http::AsyncConnection> pConnection)
{
   const core::http::Request& request = pConnection->request();
   core::http::Response& response = pConnection->response();

   if (request.queryParams().size() <= 0)
   {
      // if there are no sessions to be suspended, return an error
      response.setError(http::status::BadRequest, "No sessions specified");
      pConnection->writeResponse();
      return;
   }

   // get the sessions to suspend
   std::string sessionIds = request.queryParamValue("sessionIds");

   // get the username from the request for logging and interacting with the session
   std::string username = request.headerValue(kRStudioUserIdentityDisplay);

   // if we are in a load balanced configuration
   // send a distributed event to inform workspaces
   // executables on other nodes to also attempt this action
   if (shouldSendDistributedEvent())
   {
      json::Object data;
      data["sessionIds"] = sessionIds;
      data["username"] = username;
      DistributedEvent event(DistEvtSuspendSessions, data, kDistEvtTargetWorkspacesOp);
      distributed_events::emitDistributedEvent(kDistEvtTargetWorkspacesOp, kDistEvtTargetWorkspacesOp, event);
   }

   // build a vector of session ids to suspend
   std::vector<std::string> sessionsToSuspend;
   boost::split(sessionsToSuspend, sessionIds, boost::is_any_of(","));

   // perform the session(s) suspend
   Error error = api::performOperationOnSessions(sessionsToSuspend, api::Suspend, username, pConnection);
   if (error)
   {
      response.setError(error);
   }
   else
   {
      response.setStatusCode(http::status::Ok);
   }

   pConnection->writeResponse();
}

void updateSessionLaunchParamsHandler(
      const http::Request& request, core::http::Response* pResponse)
{
   json::Value params;
   if (params.parse(request.body()) && !params.isObject())
   {
      Error error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);
      LOG_ERROR(error);
      pResponse->setError(error);
      return;
   }

   std::string sessionId;
   json::Object launchParams;
   Error error = json::readObject(params.getObject(),
            "session_id", sessionId,
            "launch_parameters", launchParams);
   if (error)
   {
      LOG_ERROR(error);
      pResponse->setError(error);
      return;
   }

   std::string sessionUrl, projectId;
   error = api::updateSessionLaunchParams(sessionId, launchParams, &sessionUrl, &projectId);
   if (error)
   {
      LOG_ERROR(error);
      pResponse->setError(error);
      return;
   }

   // For api clients, responding with the url and project_id. The homepage stores these and doesn't look
   // at the response but since you need at least the url to join, might as well return it here in case it
   // has changed, and to keep users from having to keep it.
   json::Object result;
   result["url"] = sessionUrl;
   result["project_id"] = projectId;

   // return the new URL and ID
   pResponse->setNoCacheHeaders();
   pResponse->setContentType("application/json");
   std::stringstream str;
   result.write(str);
   pResponse->setBody(str);
   pResponse->setStatusCode(http::status::Ok);
}

void downloadSessionRequestHandler(const core::http::Request& request,
                                   core::http::Response* pResponse)
{
   using namespace r_util;

   std::string sessionUrlParam = request.queryParamValue("sessionUrl");
   if (sessionUrlParam.empty())
   {
      pResponse->setError(http::status::BadRequest, "Invalid session file specified");
      return;
   }

   std::string sessionUrl = sessionUrlParam;

   json::Object payload;
   payload["sessionUrl"] = sessionUrl;

   std::string serverUrl;
   std::string hostScopePath;
   parseSessionUrl(sessionUrl, nullptr, &hostScopePath, nullptr);

   if (!hostScopePath.empty())
   {
      // extract the base url
      size_t pos = sessionUrl.find(hostScopePath);
      serverUrl = sessionUrl.substr(0, pos);
   }
   payload["serverUrl"] = serverUrl;

   pResponse->setContentType("application/x-rdp-rsp");
   pResponse->setBody(payload.write());
}


void closeProjectHandler(boost::shared_ptr<http::AsyncConnection> pConnection)
{
   const core::http::Request& request = pConnection->request();
   core::http::Response& response = pConnection->response();

   if (request.queryParams().size() <= 0)
   {
      response.setError(http::status::BadRequest, "No projectId specified");
      pConnection->writeResponse();
      return;
   }

   core::r_util::ProjectId projectId(request.queryParamValue("projectId"));

   Error error = closeProject(options().userScratchPath(), projectId);
   if (error)
   {
      response.setError(error);
   }
   else
   {
      response.setStatusCode(http::status::Ok);
      api::sessionEvents().onSessionChanged();
   }

   pConnection->writeResponse();
}


void initialize()
{
   Error error = socket_rpc::initialize();
   if (error)
      LOG_ERROR(error);

   error = initializeMruPath();
   if (error)
      LOG_ERROR(error);

   // force creation of ModelRequestManager
   modelRequestManager();
}


} // namespace home
} // namespace workspaces
} // namespace session
} // namespace rstudio
