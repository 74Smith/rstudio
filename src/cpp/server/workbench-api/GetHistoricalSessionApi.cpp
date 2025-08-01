/*
 * GetHistoricalSessionApi.cpp
 *
 * Copyright (C) 2025 by Posit, PBC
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

#include "GetHistoricalSessionApi.hpp"
#include "WorkbenchApi.hpp"

#include <server/auth/api/AuthToken.hpp>
#include <server/auth/api/AuthTokenStore.hpp>
#include <server/DBSessionStoragePolicy.hpp>

#include <server_core/ServerDatabase.hpp>
#include <server_core/AuditDatabase.hpp>

#include <boost/regex.hpp>

#include <core/r_util/RSessionContext.hpp>
#include <session/SessionWorkspaces.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace api {

Error recordToJsonObject(std::unordered_map<int, std::string> userKeyToUsernameMap, 
                         bool includeJobs, 
                         const std::vector<std::pair<storage::DefaultAuditDBSessionPolicy::SessionRecord, storage::DefaultAuditDBSessionPolicy::JobRecord>>& records,
                         core::json::Object& resultObj)
{
   core::json::Array sessions;

   // Map SessionRecord and JobRecord objects to JSON output
   // The order here attempts to mirror the order of the Workbench API documentation
   // on WorkbenchSession and WorkbenchJob JSON objects
   // Some fields don't exist for historical jobs, so comments are made as "placeholders"
   // to help when comparing these values to the API docs
   for (const auto& record : records)
   {
      const auto& sessionRecord = record.first;
      const auto& jobRecord = record.second;

      // Create WorkbenchSession JSON object
      core::json::Object sessionObj;
      
      // name 
      sessionObj["id"] = sessionRecord.id_;

      // Add the username if we know it, otherwise add a json null value
      // This can happen if we have a session record for a user who's beed deleted from the
      // licensed_users table
      auto userIt = userKeyToUsernameMap.find(jobRecord.licensed_user_key_);
      if (userIt != userKeyToUsernameMap.end())
         sessionObj["username"] = userIt->second;
      else
         sessionObj["username"] = core::json::Value();
      
      // url - Not present for historical sessions (only for active sessions)
      
      // Create LaunchParameters object from JobRecord data (in LaunchParameters order from docs)
      core::json::Object launchParams;
      // name - Not included
      if (jobRecord.cluster_.has_value())
         launchParams["cluster"] = jobRecord.cluster_.value();
      if (jobRecord.containerImage_.has_value())
         launchParams["container_image"] = jobRecord.containerImage_.value();
      if (jobRecord.placementConstraints_.has_value())
         launchParams["placement_constraints"] = jobRecord.placementConstraints_.value();
      if (jobRecord.resourceLimits_.has_value())
         launchParams["resource_limits"] = jobRecord.resourceLimits_.value();
      if (jobRecord.queues_.has_value())
         launchParams["queues"] = jobRecord.queues_.value();
      // default_image - Not included
      if (jobRecord.resourceProfile_.has_value())
         launchParams["resource_profile"] = jobRecord.resourceProfile_.value();
      // aws_role_arn - Not included
      // databricks_instance - Not included
      // snowflake_account - Not included
      // snowflake_role - Not included
      sessionObj["launch_parameters"] = launchParams;

      sessionObj["created"] = date_time::format(jobRecord.createdTimestampUTC_, date_time::kIso8601Format);
      // activity_state - Not available in audit SessionRecord
      // last_state_updated - Not available in audit SessionRecord
      
      sessionObj["label"] = sessionRecord.displayLabel_;
      sessionObj["display_name"] = sessionRecord.displayLabel_; // Using same value as label
      
      if (sessionRecord.project_.has_value())
         sessionObj["project"] = sessionRecord.project_.value();
      // project_id - Not available in audit SessionRecord
      // working_dir - Not available in audit SessionRecord
      
      if (sessionRecord.isRunning_.has_value())
         sessionObj["running"] = sessionRecord.isRunning_.value();
      if (sessionRecord.isExecuting_.has_value())
         sessionObj["executing"] = sessionRecord.isExecuting_.value();
      if (sessionRecord.isSavePromptRequired_.has_value())
         sessionObj["save_prompt_required"] = sessionRecord.isSavePromptRequired_.value();
      
      sessionObj["last_used"] = date_time::format(sessionRecord.lastUsedTimestampUTC_, date_time::kIso8601Format);
      
      if (sessionRecord.rVersion_.has_value())
         sessionObj["r_version"] = sessionRecord.rVersion_.value();
      if (sessionRecord.rVersionLabel_.has_value())
         sessionObj["r_version_label"] = sessionRecord.rVersionLabel_.value();
      if (sessionRecord.rVersionHome_.has_value())
         sessionObj["r_version_home"] = sessionRecord.rVersionHome_.value();
      
      // suspend_size - Not available in audit SessionRecord
      
      sessionObj["workbench"] = sessionRecord.workbench_;

      // Create WorkbenchJob JSON object if we have job data
      if (includeJobs && !jobRecord.id_.empty())
      {
         core::json::Object jobObj;

         // WorkbenchJob fields in order from interface_api.gen.qmd:
         
         if (jobRecord.jobName_.has_value())
            jobObj["name"] = jobRecord.jobName_.value();
         if (jobRecord.cluster_.has_value())
            jobObj["cluster"] = jobRecord.cluster_.value();
         if (jobRecord.executable_.has_value())
            jobObj["exe"] = jobRecord.executable_.value();
         if (jobRecord.args_.has_value())
            jobObj["args"] = jobRecord.args_.value();
         if (jobRecord.command_.has_value())
            jobObj["command"] = jobRecord.command_.value();
         if (jobRecord.workingDirectory_.has_value())
            jobObj["working_directory"] = jobRecord.workingDirectory_.value().getAbsolutePath();
         
         // user - Could be derived from licensed_user_key_ but requires additional lookup
         
         if (jobRecord.queues_.has_value())
            jobObj["queues"] = jobRecord.queues_.value();
         if (jobRecord.tags_.has_value())
            jobObj["tags"] = jobRecord.tags_.value();
         
         jobObj["id"] = jobRecord.id_;
         
         if (jobRecord.containerImage_.has_value())
            jobObj["container"] = jobRecord.containerImage_.value();
         if (jobRecord.host_.has_value())
            jobObj["host"] = jobRecord.host_.value();
         if (jobRecord.groupName_.has_value())
            jobObj["group"] = jobRecord.groupName_.value();
         
         jobObj["status"] = jobRecord.status_;
         if (jobRecord.statusMessage_.has_value())
            jobObj["statusMessage"] = jobRecord.statusMessage_.value();
         if (jobRecord.statusCode_.has_value())
            jobObj["statusCode"] = jobRecord.statusCode_.value();
         
         // pid - Not stored in audit database (only available for active jobs)
         
         jobObj["exitCode"] = jobRecord.exitCode_;
         
         // stdoutFile - Not stored in audit database (only available for active jobs)
         // stderrFile - Not stored in audit database (only available for active jobs)
         
         // Convert timestamps to ISO strings (as shown in API examples)
         jobObj["submissionTime"] = date_time::format(jobRecord.createdTimestampUTC_, date_time::kIso8601Format);
         jobObj["lastUpdateTime"] = date_time::format(jobRecord.lastStateUpdatedTimestampUTC_, date_time::kIso8601Format);
         jobObj["terminatedTime"] = date_time::format(jobRecord.terminatedTimestampUTC_, date_time::kIso8601Format);
         if (jobRecord.runningTimestampUTC_.has_value())
            jobObj["runningTimestamp"] = date_time::format(jobRecord.runningTimestampUTC_.value(), date_time::kIso8601Format);

         sessionObj["job"] = jobObj;
      }

      sessions.push_back(sessionObj);
   }

   resultObj["sessions"] = sessions;

   return Success();
}

void handleGetHistoricalSessionRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(ptrConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }
   if (ptrConnection->request().method() != "POST" || request.method != kMethodGetHistoricalSession)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid request method: " + ptrConnection->request().method() +
                  " " + request.method, ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }
   json::Object params = request.kwparams;

   // Default to the beginning and end of time, respectively
   boost::posix_time::ptime filterTimeBegin = boost::posix_time::neg_infin;
   boost::posix_time::ptime filterTimeEnd = boost::posix_time::pos_infin;

   std::string username;
   bool includeJobs = false;
   bool includeAllUsersRequest = false;
   bool invalid = false;
   if (params.hasMember("filter_time_begin"))
   {
      json::Value filterTimeBeginValue = params["filter_time_begin"];
      if (filterTimeBeginValue.isString())
      {
         if (!date_time::parseUtcTimeFromIso8601String(filterTimeBeginValue.getString(), &filterTimeBegin))
         {
            LOG_INFO_MESSAGE("get_historical_session API: Invalid date-time. Expected ISO8601, got: " + filterTimeBeginValue.getString());
            invalid=true;
         }
      }
      else
         invalid = true;
      if (filterTimeBegin == boost::posix_time::not_a_date_time)
         invalid = true;
   }
   if (params.hasMember("filter_time_end"))
   {
      json::Value filterTimeEndValue = params["filter_time_end"];
      if (filterTimeEndValue.isString())
      {
         if (!date_time::parseUtcTimeFromIso8601String(filterTimeEndValue.getString(), &filterTimeEnd))
         {
            LOG_INFO_MESSAGE("get_historical_session API: Invalid date-time. Expected ISO8601, got: " + filterTimeEndValue.getString());
            invalid=true;
         }
      }
      else
         invalid = true;
      if (filterTimeEnd == boost::posix_time::not_a_date_time)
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
   if (params.hasMember("include_all_users"))
   {
      json::Value includeAllUsersVal = params["include_all_users"];
      if (includeAllUsersVal.isBool())
         includeAllUsersRequest = includeAllUsersVal.getBool();
      else
         invalid = true;
   }

   std::string authUser;
   bool isAdmin = false;
   if (includeAllUsersRequest)
   {
      // Verify we're an admin or super admin token before allowing all users
      // We don't require user for admin tokens so Chronicle can access without requiring an actual user
      if (api::validateRequest(ptrConnection, username, Permission::READ, AccessLevel::ADMIN,
                              false /* impersonate */, false /* allow cookie */, false /* require user */, &authUser))
      {
         isAdmin = true;
      }
   }
   
   // Otherwise, validate the request as a user
   if (!isAdmin && !api::validateRequest(ptrConnection, username, Permission::READ, AccessLevel::USER,
                             false /* impersonate */, false /* allow cookie */, true /* require user */, &authUser))
   {
      ptrConnection->response().setStatusCode(http::status::Unauthorized);
      ptrConnection->writeResponse();
      return;
   }
   username = authUser;

   if (invalid)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid parameters to request - expecting optional finish_time_start, finish_time_stop, and include_jobs parameters",
                  ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }

   if (username.empty())
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid parameters to request - expecting a valid username",
                  ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }

   LOG_DEBUG_MESSAGE("Getting finished_session data from the audit database for " + ptrConnection->request().debugInfo());

   // Create an audit and internal dbsessionpolicy instance
   using namespace storage;
   boost::shared_ptr<rstudio::core::database::IConnection> auditDBConnection;
   error = server_core::database::audit::getConnection(&auditDBConnection);
   if (error)
   {
      error = core::Error(boost::system::errc::not_connected,
                  "Could not get audit database connection for finished sessions request",
                  ERROR_LOCATION); 
      LOG_ERROR(error);
      writeErrorResponse(ptrConnection, error);
      return;
   }
   auto auditDBSessionPolicy = boost::make_shared<DefaultAuditDBSessionPolicy>(auditDBConnection);

   boost::shared_ptr<rstudio::core::database::IConnection> internalDBConnection = server_core::database::getConnection();
   if (!internalDBConnection)
   {
      error = core::Error(boost::system::errc::not_connected,
                  "Could not get internal database connection for finished sessions request",
                  ERROR_LOCATION); 
      LOG_ERROR(error);
      writeErrorResponse(ptrConnection, error);
      return;
   }
   auto dbSessionPolicy = boost::make_shared<DefaultInternalDBSessionPolicy>(internalDBConnection);

   std::unordered_map<int, std::string> userKeyToUsernameMap;
   std::vector<std::pair<DefaultAuditDBSessionPolicy::SessionRecord, DefaultAuditDBSessionPolicy::JobRecord>> records;
   if (includeAllUsersRequest && isAdmin)
   {
      error = dbSessionPolicy->getAllLicensedUserKeys(userKeyToUsernameMap);
      if (error)
      {
         error.addProperty("description", "Could not get all licensed user keys for finished sessions request");
         LOG_ERROR(error);
         writeErrorResponse(ptrConnection, error);
         return;
      }

      error = auditDBSessionPolicy->getAllHistoricalSessions(filterTimeBegin, filterTimeEnd, records);
   }
   else
   {
      int userKey;
      error = dbSessionPolicy->getLicensedUserKeyForUsername(username, userKey);
      if (error || userKey < 0)
      {
         error.addProperty("description", "Could not get licensed user key for username '" + username + "' for finished sessions request");
         LOG_ERROR(error);
         writeErrorResponse(ptrConnection, error);
         return;
      }
      userKeyToUsernameMap[userKey] = username;

      error = auditDBSessionPolicy->getHistoricalSessionsForUser(userKey, filterTimeBegin, filterTimeEnd, records);
   }
   
   if (error)
   {
      error.addProperty("description", "Could not get historical sessions from database");
      LOG_ERROR(error);
      writeErrorResponse(ptrConnection, error);
      return;
   }

   json::Object resultObj;
   error = recordToJsonObject(userKeyToUsernameMap, includeJobs, records, resultObj);
   if (error)
   {
      error.addProperty("description", "Could not convert finished sessions to JSON object");
      LOG_ERROR(error);
      writeErrorResponse(ptrConnection, error);
      return;
   }
   
   json::JsonRpcResponse rpcResponse;
   rpcResponse.setResult(resultObj);

   json::setJsonRpcResponse(rpcResponse, &(ptrConnection->response()));

   LOG_DEBUG_MESSAGE("Reply to get_sessions with: " + std::to_string(records.size()) + " sessions for: " + ptrConnection->request().debugInfoFinal());

   ptrConnection->writeResponse();
}

} // namespace api
} // namespace server
} // namespace rstudio
