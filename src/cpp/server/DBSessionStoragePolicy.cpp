/*
* DBSessionStoragePolicy.cpp
*
* Copyright (C) 2025 by Posit Software, PBC
*
* Unless you have received this program directly from Posit Software pursuant
* to the terms of a commercial license agreement with Posit Software, then
* this program is licensed to you under the terms of version 3 of the
* GNU Affero General Public License. This program is distributed WITHOUT
* ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
* MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
* AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
*
*/
#include <core/DateTime.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/r_util/RSessionContext.hpp>

#include <server_core/AuditDatabase.hpp>
#include <server_core/ServerDatabase.hpp>

#include <server/ServerOptions.hpp>

#include <shared_core/SafeConvert.hpp>

#include <server/DBSessionStoragePolicy.hpp>

#include <algorithm>

// Not really sure why this isn't in the include directory
#include <../job_launcher/Job.hpp>


namespace rstudio {
namespace server {

bool isTerminalJobStatus(std::string_view status)
{
   return rstudio::job_launcher::impls::Job::Status::isTerminal(std::string(status));
}

namespace storage {


DefaultInternalDBSessionPolicy::DefaultInternalDBSessionPolicy(boost::shared_ptr<rstudio::core::database::IConnection> dbConnection)
   : dbConnection_(dbConnection)
{};

std::optional<bool> DefaultInternalDBSessionPolicy::stringToBool(std::string value)
{
   if (value.empty())
   {
      return std::nullopt;
   }

   std::transform(value.begin(), value.end(), value.begin(), ::tolower);
   if (value == "true" || value == "t" || value == "1")
   {
      return true;
   }
   
    // Any other non empty value is false
    return false;
}

core::Error DefaultInternalDBSessionPolicy::getKeyLicensedUsersTable(core::system::UidType userId, std::string_view userName, int * licensedUserKey)
{
   // The SOCI library we are currently using will not accept std::string_view, const char *, char *. It only accept std::string for text 
   // fields. Not only that, but the string has to have a lifetime that outlast, both the query and the execution, so making temporary 
   // strings in our wrapper of the library won't work either. Therefore, we will convert here and hope SOCI updates in the future.
   const std::string usernameAsString(userName);

   // Do the query
   core::database::Rowset rows;
   core::database::Query userQuery = dbConnection_->query("SELECT id FROM licensed_users WHERE user_id = :user_id AND (user_name = :user_name OR posix_name = :user_name)")
      .withInput(userId, "user_id")
      .withInput(usernameAsString, "user_name");

   core::Error error = dbConnection_->execute(userQuery, rows);
   if (error)
      return error;

   // SOCI doesn't offer us a RowSet::empty, `count`, or `size` method, so we have to compare iterators
   auto firstRow = rows.begin();
   if (firstRow == rows.end())
   {
      return core::Error(boost::system::errc::invalid_argument, "User not found in database. Username: " + usernameAsString + 
         ", User ID: " + std::to_string(userId), ERROR_LOCATION);
   }

   auto secondRow = firstRow;
   ++secondRow;
   if (secondRow != rows.end())
   {
      return core::Error(boost::system::errc::invalid_argument, "Multiple users found in database. Username: " + usernameAsString + 
         ", User ID: " + std::to_string(userId), ERROR_LOCATION);
   }

   *licensedUserKey = firstRow->get<int>("id", -1);
   if (*licensedUserKey == -1)
   {
      // This should never happen unless the DB wrapper, SOCI library, or schema changes
      return core::Error(boost::system::errc::invalid_argument, "ID for row in licensed_users was not a valid integer. Username: " + usernameAsString + 
         ", User ID: " + std::to_string(userId), ERROR_LOCATION);
   }

   return core::Success();
}

core::Error DefaultInternalDBSessionPolicy::recordSessionLaunch(std::string_view sessionId, core::system::UidType userId, std::string_view userName,
   std::string_view workbench, std::string_view project, const core::FilePath & workingDir, std::string_view displayLabel, 
   const core::json::Object & launchParamsJson, size_t * numAffectedRows)
{
   if (numAffectedRows)
      *numAffectedRows = 0;

   std::string sessionIdAsString(sessionId);
   if (sessionId.size() != 8) // Length of short session id
   {
      // Perhaps the caller passed in the long SessionScope id rather than the shorter session id
      if (sessionId.size() == 24)
         sessionIdAsString = sessionId.substr(16, 8);
      else
         return core::Error(boost::system::errc::invalid_argument, "Session ID is expected to be 8 characters long.", ERROR_LOCATION);
   }

   // The SOCI library we are currently using will not accept std::string_view, const char *, or char *. It only accepts std::string for text 
   // fields. Not only that, but the string has to have a lifetime that outlasts, both the query and the execution, so making temporary 
   // strings in our wrapper of the library won't work either. Therefore, we will convert here and hope SOCI updates in the future, such that
   // this will be the only location needing edits when they do.
   const std::string usernameAsString(userName);
   const std::string workbenchAsString(workbench);
   const std::string projectAsString(project);
   const std::string displayLabelAsString(displayLabel);

   // These are params that need to be transformed
   std::string workingDirAsString = workingDir.getAbsolutePath();
   std::replace(workingDirAsString.begin(), workingDirAsString.end(), '\\', '/');

   // TODO - The JSON here is not consistant, in that, it sometimes uses an empty string and sometimes just omits the field.
   //        For example container_image appears as \"\". For now, we are taking what we are given.
   const std::string launchParamsAsString = launchParamsJson.write();

   // These are values that were not passed in as params which we will set according to a launching context
   const std::string createdTime = core::safe_convert::numberToString(core::date_time::millisecondsSinceEpoch());
   const std::string lastUsedTime = createdTime;
   const std::string lastStateUpdatedTime = createdTime;

   // The following fields are populated by the session later:
   // r_version
   // r_version_label
   // r_version_home
   // save_prompt_required

   // We must get the Foreign Key for the user from licensed_users
   int licensedUserFK = -1;
   core::Error error = getKeyLicensedUsersTable(userId, usernameAsString, &licensedUserFK);
   if (error)
      return error;

   // We don't want to have a failed insert with constraint_violation when another node insert before we do, so we write the statement this way
   // If another node got to it first, then the data it inserted with is used
   const std::string statement =
      "INSERT INTO active_session_metadata(session_id, user_id, workbench, created, last_used, project, working_directory, "
      "   activity_state, label, launch_parameters, save_prompt_required, executing, running, last_state_updated, initial) "
      "SELECT :session_id, :user_id, :workbench, :created, :last_used, :project, :working_directory, "
      "   :activity_state, :label, :launch_parameters, :save_prompt_required, :executing, :running, :last_state_updated, :initial "
      "WHERE NOT EXISTS ( "
      "   SELECT 1 FROM active_session_metadata WHERE session_id = :session_id"
      ")";
   
   core::database::Query query = dbConnection_->query(statement)
      .withInput(sessionIdAsString, "session_id")
      .withInput(licensedUserFK, "user_id")
      .withInput(workbenchAsString, "workbench")
      .withInput(createdTime, "created")
      .withInput(lastUsedTime, "last_used")
      .withInput(projectAsString, "project")
      .withInput(workingDirAsString, "working_directory")
      .withInput(core::r_util::kActivityStateLaunching, "activity_state")
      .withInput(displayLabelAsString, "label")
      .withInput(launchParamsAsString, "launch_parameters")
      .withInput(falseAsString_, "save_prompt_required")
      .withInput(falseAsString_, "executing")
      .withInput(falseAsString_, "running")
      .withInput(lastStateUpdatedTime, "last_state_updated")
      .withInput(trueAsString_, "initial");

   error = dbConnection_->execute(query);
   if (error)
      return error;

   if (numAffectedRows)
      *numAffectedRows = query.getAffectedRows();

   return core::Success();
}

[[nodiscard]] core::Error DefaultInternalDBSessionPolicy::recordSessionPending(std::string_view sessionId, size_t * numAffectedRows)
{
   if (numAffectedRows)
      *numAffectedRows = 0;

   std::string sessionIdAsString(sessionId);
   if (sessionId.size() != 8) // Length of short session id
   {
      // Perhaps the caller passed in the long SessionScope id rather than the shorter session id
      if (sessionId.size() == 24)
         sessionIdAsString = sessionId.substr(16, 8);
      else
         return core::Error(boost::system::errc::invalid_argument, "Session ID is expected to be 8 characters long.", ERROR_LOCATION);
   }

   const std::string lastUsedTime = core::safe_convert::numberToString(core::date_time::millisecondsSinceEpoch());
   const std::string lastStateUpdatedTime = lastUsedTime;

   core::database::Query query = dbConnection_->query("UPDATE active_session_metadata SET "
      "activity_state = :pending_state, "
      "last_used = :last_used, "
      "last_state_updated = :last_state_updated "
      "WHERE session_id = :session_id AND activity_state = :launching_state")
      .withInput(core::r_util::kActivityStatePending, "pending_state")
      .withInput(lastUsedTime, "last_used")
      .withInput(lastStateUpdatedTime, "last_state_updated")
      .withInput(sessionIdAsString, "session_id")
      .withInput(core::r_util::kActivityStateLaunching, "launching_state");

   core::Error error = dbConnection_->execute(query);
   if (error)
      return error;

   if (numAffectedRows)
      *numAffectedRows = query.getAffectedRows();

   return core::Success();
}

[[nodiscard]] core::Error DefaultInternalDBSessionPolicy::recordSessionRunning(std::string_view sessionId, size_t * numAffectedRows)
{
   if (numAffectedRows)
      *numAffectedRows = 0;

   std::string sessionIdAsString(sessionId);
   if (sessionId.size() != 8) // Length of short session id
   {
      // Perhaps the caller passed in the long SessionScope id rather than the shorter session id
      if (sessionId.size() == 24)
         sessionIdAsString = sessionId.substr(16, 8);
      else
         return core::Error(boost::system::errc::invalid_argument, "Session ID is expected to be 8 characters long.", ERROR_LOCATION);
   }

   const std::string runningStateTimestamp = boost::posix_time::to_iso_string(boost::posix_time::microsec_clock::universal_time());
   const std::string lastUsedTime = core::safe_convert::numberToString(core::date_time::millisecondsSinceEpoch());
   const std::string lastStateUpdatedTime = lastUsedTime;

   core::database::Query query = dbConnection_->query("UPDATE active_session_metadata SET "
      "activity_state = :activity_state, "
      "running_timestamp = :running_timestamp, "
      "last_used = :last_used, "
      "last_state_updated = :last_state_updated, "
      "running = :running "
      "WHERE session_id = :session_id AND activity_state IN (:launching_state, :pending_state)")
      .withInput(core::r_util::kActivityStateRunning, "activity_state")
      .withInput(runningStateTimestamp, "running_timestamp")
      .withInput(lastUsedTime, "last_used")
      .withInput(lastStateUpdatedTime, "last_state_updated")
      .withInput(trueAsString_, "running")
      .withInput(sessionIdAsString, "session_id")
      .withInput(core::r_util::kActivityStateLaunching, "launching_state")
      .withInput(core::r_util::kActivityStatePending, "pending_state");

   core::Error error = dbConnection_->execute(query);
   if (error)
      return error;

   if (numAffectedRows)
      *numAffectedRows = query.getAffectedRows();

   return core::Success();
}

core::Error DefaultInternalDBSessionPolicy::getSessionRecord(std::string_view sessionId, SessionRecord * sessionRecord)
{
   sessionRecord->sessionId_ = sessionId;
   if (sessionId.size() != 8) // Length of short session id
   {
      // Perhaps the caller passed in the long SessionScope id rather than the shorter session id
      if (sessionId.size() == 24)
         sessionRecord->sessionId_ = sessionId.substr(16, 8);
      else
         return core::Error(boost::system::errc::invalid_argument, "Session ID is expected to be 8 characters long.", ERROR_LOCATION);
   }

   core::database::Query query = dbConnection_->query("SELECT user_id, workbench, created, running_timestamp, last_used, r_version, r_version_label, r_version_home, "
      "project, working_directory, activity_state, label, launch_parameters, save_prompt_required, executing, running, last_state_updated, initial, last_resumed, "
      "blocking_suspend, suspend_timestamp FROM active_session_metadata WHERE session_id = :session_id")
      .withInput(sessionRecord->sessionId_, "session_id");

   core::database::Rowset rows;
   core::Error error = dbConnection_->execute(query, rows);
   if (error)
      return error;

   auto firstRow = rows.begin();
   if (firstRow == rows.end())
   {
      return core::Error(boost::system::errc::invalid_argument, "Session record not found for id: " + std::string(sessionId), ERROR_LOCATION);
   }

   auto secondRow = firstRow;  // Order of these two operations is important
   ++secondRow;                // because you can only iterate through a rowset once
   if (secondRow != rows.end())
   {
      LOG_WARNING_MESSAGE("Multiple session records found in database for: " + std::string(sessionId) + " . Using the first row in the result.");
   }

   if (error = rows.getValue<int>(firstRow, "user_id", &(sessionRecord->userFK_))) { return error;}
   if (error = rows.getValue<std::string>(firstRow, "workbench", &(sessionRecord->workbench_))) { return error; }
   if (error = rows.getMillisecondSinceEpochStrValue(firstRow, "created", &(sessionRecord->createdTimestampUTC_))) { return error; }
   if (error = rows.getISO8601StrValue(firstRow, "running_timestamp", &(sessionRecord->runningTimestampUTC_))) { return error; }
   if (error = rows.getMillisecondSinceEpochStrValue(firstRow, "last_used", &(sessionRecord->lastUsedTimestampUTC_))) { return error; }
   if (error = rows.getOptionalValue<std::string>(firstRow, "r_version", &(sessionRecord->rVersion_))) { return error; }
   if (error = rows.getOptionalValue<std::string>(firstRow, "r_version_label", &(sessionRecord->rVersionLabel_))) { return error; }
   if (error = rows.getOptionalValue<std::string>(firstRow, "r_version_home", &(sessionRecord->rVersionHome_))) { return error; }
   if (error = rows.getOptionalValue<std::string>(firstRow, "project", &(sessionRecord->project_))) { return error; }
   if (error = rows.getFilepathStrValue(firstRow, "working_directory", &(sessionRecord->workingDirectory_))) { return error; }
   if (error = rows.getValue<std::string>(firstRow, "activity_state", &(sessionRecord->activityState_))) { return error; }
   if (error = rows.getValue<std::string>(firstRow, "label", &(sessionRecord->displayLabel_))) { return error; }
   if (error = rows.getJSONStrValue(firstRow, "launch_parameters", &(sessionRecord->launchParamsJson_))) { return error; }
   if (error = rows.getBoolStrValue(firstRow, "save_prompt_required", &(sessionRecord->isSavePromptRequired_))) { return error; }
   if (error = rows.getBoolStrValue(firstRow, "executing", &(sessionRecord->isExecuting_))) { return error; }
   if (error = rows.getBoolStrValue(firstRow, "running", &(sessionRecord->isRunning_))) { return error; }
   if (error = rows.getMillisecondSinceEpochStrValue(firstRow, "last_state_updated", &(sessionRecord->lastStateUpdatedTimestampUTC_))) { return error; }
   if (error = rows.getBoolStrValue(firstRow, "initial", &(sessionRecord->isInitial_))) { return error; }
   if (error = rows.getISO8601StrValue(firstRow, "last_resumed", &(sessionRecord->lastResumedTimestampUTC_))) { return error; }
   if (error = rows.getOptionalValue<std::string>(firstRow, "blocking_suspend", &(sessionRecord->blockingSuspend_))) { return error; }
   if (error = rows.getISO8601StrValue(firstRow, "suspend_timestamp", &(sessionRecord->suspendTimestampUTC_))) { return error; }

   return core::Success();
}

core::Error DefaultInternalDBSessionPolicy::deleteSessionRecord(std::string_view sessionId, size_t * numAffectedRows)
{
   std::string sessionIdAsString(sessionId);
   if (sessionId.size() != 8) // Length of short session id
   {
      // Perhaps the caller passed in the long SessionScope id rather than the shorter session id
      if (sessionId.size() == 24)
         sessionIdAsString = sessionId.substr(16, 8);
      else
         return core::Error(boost::system::errc::invalid_argument, "Session ID is expected to be 8 characters long.", ERROR_LOCATION);
   }

   core::database::Query query = dbConnection_->query("DELETE FROM active_session_metadata WHERE session_id = :session_id")
      .withInput(sessionIdAsString, "session_id");

   core::Error error = dbConnection_->execute(query);
   if (error)
      return error;

   if (numAffectedRows)
      *numAffectedRows = query.getAffectedRows();

   return core::Success();
}

core::Error DefaultInternalDBSessionPolicy::getLicensedUserKeyForUsername(const std::string& userName, int& licensedUserKey)
{
   core::database::Rowset rows;
   core::database::Query userQuery = dbConnection_->query("SELECT id FROM licensed_users WHERE user_name = :user_name")
      .withInput(userName, "user_name");

   core::Error error = dbConnection_->execute(userQuery, rows);
   if (error)
      return error;

   auto firstRow = rows.begin();
   if (firstRow == rows.end())
   {
      return core::Error(boost::system::errc::invalid_argument, "User not found in database for username: " + userName, ERROR_LOCATION);
   }

   auto secondRow = firstRow;
   ++secondRow;
   if (secondRow != rows.end())
   {
      return core::Error(boost::system::errc::invalid_argument, "Multiple users found in database for username: " + userName, ERROR_LOCATION);
   }

   licensedUserKey = firstRow->get<int>("id", -1);
   if (licensedUserKey == -1)
   {
      // This should never happen unless the DB wrapper, SOCI library, or schema changes
      return core::Error(boost::system::errc::invalid_argument, "ID for row in licensed_users was not a valid integer. Username: " + userName, ERROR_LOCATION);
   }

   return core::Success();
}

core::Error DefaultInternalDBSessionPolicy::getAllLicensedUserKeys(std::unordered_map<int, std::string>& userKeyToUsernameMap)
{
   core::database::Rowset rows;
   core::database::Query userQuery = dbConnection_->query("SELECT id, user_name FROM licensed_users");
   core::Error error = dbConnection_->execute(userQuery, rows);
   if (error)
      return error;

   for (const auto& row : rows)
   {
      int userId = row.get<int>("id");
      std::string userName = row.get<std::string>("user_name");
      if (userName.empty())
      {
         LOG_WARNING_MESSAGE("User name is empty for user id: " + std::to_string(userId) + ". This may indicate a data integrity issue.");
         continue; // Skip this user if the name is empty
      }
      userKeyToUsernameMap[userId] = userName;
   }

   return core::Success();
}

DefaultAuditDBSessionPolicy::DefaultAuditDBSessionPolicy(boost::shared_ptr<rstudio::core::database::IConnection> dbConnection)
   : dbConnection_(dbConnection)
{}

core::Error DefaultAuditDBSessionPolicy::createJobRecord(const JobRecord & jobRecord, size_t * numAffectedRows, int * jobKey)
{
   if (numAffectedRows)
      *numAffectedRows = 0;

   if (jobKey)
      *jobKey = -1;

   // Unfortunatly, we can't modify our database interface to take types like FilePath, ptime, or json, or boost optionals containing those types
   // and do the translations to string there, because the SOCI lib requires we call into it with l-value whose lifetime will survice past the binding
   // calls when we make the query and the execution of that query.
   if (jobRecord.createdTimestampUTC_.is_not_a_date_time())
   {
      return core::Error(boost::system::errc::invalid_argument, "Cannot record job " + jobRecord.id_ + " to audit database. Created timestamp "
         "is not a valid datetime and the field is NOT NULL.", ERROR_LOCATION);
   }
   std::string createdTimeAsString = boost::posix_time::to_iso_string(jobRecord.createdTimestampUTC_);

   if (jobRecord.terminatedTimestampUTC_.is_not_a_date_time())
   {
      return core::Error(boost::system::errc::invalid_argument, "Cannot record job " + jobRecord.id_ + " to audit database. Terminated timestamp "
         "is not a valid datetime and the field is NOT NULL.", ERROR_LOCATION);
   }
   std::string terminatedTimeAsString = boost::posix_time::to_iso_string(jobRecord.terminatedTimestampUTC_);

   if (jobRecord.lastStateUpdatedTimestampUTC_.is_not_a_date_time())
   {
      return core::Error(boost::system::errc::invalid_argument, "Cannot record job " + jobRecord.id_ + " to audit database. Last State Updated timestamp "
         "is not a valid datetime and the field is NOT NULL.", ERROR_LOCATION);
   }
   std::string lastStateUpdatedTimeAsString = boost::posix_time::to_iso_string(jobRecord.lastStateUpdatedTimestampUTC_);

   boost::optional<std::string> queuesAsOptionalString;
   if (jobRecord.queues_.has_value())
      queuesAsOptionalString = jobRecord.queues_.value().write();

   boost::optional<std::string> workingDirectoryAsOptionalString;
   if (jobRecord.workingDirectory_.has_value())
   {
      std::string workingDirAsString = jobRecord.workingDirectory_.value().getAbsolutePath();
      std::replace(workingDirAsString.begin(), workingDirAsString.end(), '\\', '/');
      workingDirectoryAsOptionalString = workingDirAsString;
   }

   boost::optional<std::string> placementConstraintsAsOptionalString;
   if (jobRecord.placementConstraints_.has_value())
      placementConstraintsAsOptionalString = jobRecord.placementConstraints_.value().write();

   boost::optional<std::string> mountsAsOptionalString;
   if (jobRecord.mounts_.has_value())
      mountsAsOptionalString = jobRecord.mounts_.value().write();

   boost::optional<std::string> configAsOptionalString;
   if (jobRecord.config_.has_value())
      configAsOptionalString = jobRecord.config_.value().write();

   boost::optional<std::string> resourceLimitsAsOptionalString;
   if (jobRecord.resourceLimits_.has_value())
      resourceLimitsAsOptionalString = jobRecord.resourceLimits_.value().write();

   boost::optional<std::string> runningTimeAsOptionalString;
   if (jobRecord.runningTimestampUTC_.has_value() && jobRecord.runningTimestampUTC_.value() != boost::posix_time::not_a_date_time)
      runningTimeAsOptionalString = boost::posix_time::to_iso_string(jobRecord.runningTimestampUTC_.value());

   boost::optional<std::string> argsAsOptionalString;
   if (jobRecord.args_.has_value())
      argsAsOptionalString = jobRecord.args_.value().write();

   boost::optional<std::string> tagsAsOptionalString;
   if (jobRecord.tags_.has_value())
      tagsAsOptionalString = jobRecord.tags_.value().write();

   boost::optional<std::string> environmentAsOptionalString;
   if (jobRecord.environment_.has_value())
      environmentAsOptionalString = jobRecord.environment_.value().write();

   boost::optional<std::string> submissionTimeAsOptionalString;
   if (jobRecord.submissionTimestampUTC_.has_value() && jobRecord.submissionTimestampUTC_.value() != boost::posix_time::not_a_date_time)
      submissionTimeAsOptionalString = boost::posix_time::to_iso_string(jobRecord.submissionTimestampUTC_.value());

   boost::optional<std::string> metaDataAsOptionalString;
   if (jobRecord.metaData_.has_value())
      metaDataAsOptionalString = jobRecord.metaData_.value().write();

   // We use WHERE NOT EXISTS in the load balanced case where another workbench node might have already added this job to the database. 
   // Job IDs aren't guaranteed to be unique in the fullness of time, but combined with the creation timestamp makes for a good uniqueness guarantee
   std::string statement =
      "INSERT INTO jobs(id, cluster, name, licensed_user_key, groupname, queues, working_directory, container_image, host, placement_constraints, mounts, config, resource_limits, "
      "   status, status_message, status_code, exit_code, created_timestamp, running_timestamp, terminated_timestamp, last_state_updated_timestamp, "
      "   command, exe, args, stdin, tags, environment, submission_timestamp, metadata, resource_profile, instance_id) "
      "SELECT :id, :cluster, :name, :licensed_user_key, :groupname, :queues, :working_directory, :container_image, :host, :placement_constraints, :mounts, :config, :resource_limits, "
      "   :status, :status_message, :status_code, :exit_code, :created_timestamp, :running_timestamp, :terminated_timestamp, :last_state_updated_timestamp, "
      "   :command, :exe, :args, :stdin, :tags, :environment, :submission_timestamp, :metadata, :resource_profile, :instance_id "
      "WHERE NOT EXISTS ( "
      "   SELECT 1 FROM jobs WHERE id = :id AND created_timestamp = :created_timestamp "
      ") ";

   core::database::Query query = dbConnection_->query(statement)
      .withInput(jobRecord.id_, "id")
      .withOptionalInput(jobRecord.cluster_, "cluster")
      .withOptionalInput(jobRecord.jobName_, "name")
      .withInput(jobRecord.licensed_user_key_, "licensed_user_key")
      .withOptionalInput(jobRecord.groupName_, "groupname")
      .withOptionalInput(queuesAsOptionalString, "queues")
      .withOptionalInput(workingDirectoryAsOptionalString, "working_directory")
      .withOptionalInput(jobRecord.containerImage_, "container_image")
      .withInput(jobRecord.host_, "host")
      .withOptionalInput(placementConstraintsAsOptionalString, "placement_constraints")
      .withOptionalInput(mountsAsOptionalString, "mounts")
      .withOptionalInput(configAsOptionalString, "config")
      .withOptionalInput(resourceLimitsAsOptionalString, "resource_limits")
      .withInput(jobRecord.status_, "status")
      .withOptionalInput(jobRecord.statusMessage_, "status_message")
      .withOptionalInput(jobRecord.statusCode_, "status_code")
      .withInput(jobRecord.exitCode_, "exit_code")
      .withInput(createdTimeAsString, "created_timestamp")
      .withOptionalInput(runningTimeAsOptionalString, "running_timestamp")
      .withInput(terminatedTimeAsString, "terminated_timestamp")
      .withInput(lastStateUpdatedTimeAsString, "last_state_updated_timestamp")
      .withOptionalInput(jobRecord.command_, "command")
      .withOptionalInput(jobRecord.executable_, "exe")
      .withOptionalInput(argsAsOptionalString, "args")
      .withOptionalInput(jobRecord.stdin_, "stdin")
      .withOptionalInput(tagsAsOptionalString, "tags")
      .withOptionalInput(environmentAsOptionalString, "environment")
      .withOptionalInput(submissionTimeAsOptionalString, "submission_timestamp")
      .withOptionalInput(metaDataAsOptionalString, "metadata")
      .withOptionalInput(jobRecord.resourceProfile_, "resource_profile")
      .withOptionalInput(jobRecord.instanceId_, "instance_id");

   core::Error error = dbConnection_->execute(query);
   if (error)
      return error;

   if (numAffectedRows)
      *numAffectedRows = query.getAffectedRows();

   // Unfortunately sqlite < 3.35 does not support 'returning' and we are stuck because we support RHEL8
   // So we'll have to query after the insertion for the key that was generated. This isn't fullproof 
   // in a loadbalanced env, because another node could have inserted betwween these two queries, but
   // we'll get very close to safe using the most recent and the id.
   if (numAffectedRows && jobKey && *numAffectedRows == 1)
   {
      std::string statement = "SELECT job_key FROM jobs WHERE id = :id ORDER BY terminated_timestamp DESC LIMIT 1";

      core::database::Query query = dbConnection_->query(statement)
         .withInput(jobRecord.id_, "id")
         .withOutput(*jobKey);

      core::Error error = dbConnection_->execute(query);
      if (error)
         return error;
   }

   return core::Success();
}

core::Error DefaultAuditDBSessionPolicy::createSessionRecord(const SessionRecord & sessionRecord, size_t * numAffectedRows, int * sessionKey)
{
   if (numAffectedRows)
      *numAffectedRows = 0;

   // Unfortunatly, we can't modify our database interface to take types like FilePath, ptime, or json, or boost optionals containing those types
   // and do the translations to string there, because the SOCI lib requires we call into it with l-value whose lifetime will survice past the binding
   // calls when we make the query and the execution of that query.
   if (sessionRecord.lastUsedTimestampUTC_.is_not_a_date_time())
   {
      return core::Error(boost::system::errc::invalid_argument, "Cannot record session " + sessionRecord.id_ + " to audit database. "
         "Last used timestamp is not a valid datetime and the field is NOT NULL.", ERROR_LOCATION);
   }
   std::string lastUsedTimeAsString = boost::posix_time::to_iso_string(sessionRecord.lastUsedTimestampUTC_);

   boost::optional<std::string> isSavePromptRequiredAsOptionalString;
   if (sessionRecord.isSavePromptRequired_.has_value())
      isSavePromptRequiredAsOptionalString = core::safe_convert::numberToString<bool>(sessionRecord.isSavePromptRequired_.value());

   boost::optional<std::string> isExecutingAsOptionalString;
   if (sessionRecord.isExecuting_.has_value())
      isExecutingAsOptionalString = core::safe_convert::numberToString<bool>(sessionRecord.isExecuting_.value());

   boost::optional<std::string> isRunningAsOptionalString;
   if (sessionRecord.isRunning_.has_value())
      isRunningAsOptionalString = core::safe_convert::numberToString<bool>(sessionRecord.isRunning_.value());

   boost::optional<std::string> isInitialAsOptionalString;
   if (sessionRecord.isInitial_.has_value())
      isInitialAsOptionalString = core::safe_convert::numberToString<bool>(sessionRecord.isInitial_.value());

   boost::optional<std::string> lastResumedTimeAsOptionalString;
   if (sessionRecord.lastResumedTimestampUTC_.has_value() && sessionRecord.lastResumedTimestampUTC_.value() != boost::posix_time::not_a_date_time)
      lastResumedTimeAsOptionalString = boost::posix_time::to_iso_string(sessionRecord.lastResumedTimestampUTC_.value());

   boost::optional<std::string> suspendTimeAsOptionalString;
   if (sessionRecord.suspendTimestampUTC_.has_value() && sessionRecord.suspendTimestampUTC_.value() != boost::posix_time::not_a_date_time)
      suspendTimeAsOptionalString = boost::posix_time::to_iso_string(sessionRecord.suspendTimestampUTC_.value());

   // We use WHERE NOT EXISTS in the load balanced case where another workbench node might have already added this session to the database. 
   // Job FKs are unique for a given session must be unique (even for suspended sessions, which get a new Job when they resume). We don't use the Session ID because those are reused for resumed sessions
   const std::string statement =
      "INSERT INTO sessions(id, job_fk, workbench, last_used_timestamp, r_version, r_version_label, r_version_home, project, label, "
      "   is_save_prompt_required, is_executing, is_running, is_initial, last_resumed_timestamp, blocking_suspend, suspend_timestamp) "
      "SELECT :id, :job_fk, :workbench, :last_used_timestamp, :r_version, :r_version_label, :r_version_home, :project, :label, "
      "   :is_save_prompt_required, :is_executing, :is_running, :is_initial, :last_resumed_timestamp, :blocking_suspend, :suspend_timestamp "
      "WHERE NOT EXISTS ( "
      "   SELECT 1 FROM sessions WHERE job_fk = :job_fk "
      ")";
   
   core::database::Query query = dbConnection_->query(statement)
      .withInput(sessionRecord.id_, "id")
      .withInput(sessionRecord.jobFK_, "job_fk")
      .withInput(sessionRecord.workbench_, "workbench")
      .withInput(lastUsedTimeAsString, "last_used_timestamp")
      .withOptionalInput(sessionRecord.rVersion_, "r_version")
      .withOptionalInput(sessionRecord.rVersionLabel_, "r_version_label")
      .withOptionalInput(sessionRecord.rVersionHome_, "r_version_home")
      .withOptionalInput(sessionRecord.project_, "project")
      .withInput(sessionRecord.displayLabel_, "label")
      .withOptionalInput(isSavePromptRequiredAsOptionalString, "is_save_prompt_required")
      .withOptionalInput(isExecutingAsOptionalString, "is_executing")
      .withOptionalInput(isRunningAsOptionalString, "is_running")
      .withOptionalInput(isInitialAsOptionalString, "is_initial")
      .withOptionalInput(lastResumedTimeAsOptionalString, "last_resumed_timestamp")
      .withOptionalInput(sessionRecord.blockingSuspend_, "blocking_suspend")
      .withOptionalInput(suspendTimeAsOptionalString, "suspend_timestamp");

   core::Error error = dbConnection_->execute(query);
   if (error)
      return error;

   if (numAffectedRows)
      *numAffectedRows = query.getAffectedRows();

   // Unfortunately sqlite < 3.35 does not support 'returning' and we are stuck because we support RHEL8
   // So we'll have to query after the insertion for the key that was generated. This isn't fullproof 
   // in a loadbalanced env, because another node could have inserted betwween these two queries, but
   // we'll get very close to safe using the most recent and the id.
   if (numAffectedRows && sessionKey && *numAffectedRows == 1)
   {
      std::string statement = "SELECT session_key FROM sessions s JOIN jobs j ON s.job_fk = j.job_key "
         "WHERE s.id = :id ORDER BY j.terminated_timestamp DESC LIMIT 1";

      core::database::Query query = dbConnection_->query(statement)
         .withInput(sessionRecord.id_, "id")
         .withOutput(*sessionKey);

      core::Error error = dbConnection_->execute(query);
      if (error)
         return error;
   }

   return core::Success();
}

core::Error DefaultAuditDBSessionPolicy::getAllHistoricalSessions(const boost::posix_time::ptime & filterTimeBegin, 
                                        const boost::posix_time::ptime & filterTimeEnd,
                                        std::vector<std::pair<SessionRecord, JobRecord>> & records)
{
   return getHistoricalSessionsForUser(ALL_USERS, filterTimeBegin, filterTimeEnd, records);
}

core::Error DefaultAuditDBSessionPolicy::getHistoricalSessionsForUser(const int licensedUserFk, const boost::posix_time::ptime & filterTimeBegin, const boost::posix_time::ptime & filterTimeEnd,std::vector<std::pair<SessionRecord, JobRecord>> & records)
{
   // Build the base query
   std::string query = R"(
      SELECT 
         s.id,
         s.job_fk,
         s.workbench,
         s.last_used_timestamp,
         s.r_version,
         s.r_version_label,
         s.r_version_home,
         s.project,
         s.label,
         s.is_save_prompt_required,
         s.is_executing,
         s.is_running,
         s.is_initial,
         s.last_resumed_timestamp,
         s.blocking_suspend,
         s.suspend_timestamp,
         j.id as job_id,
         j.cluster,
         j.name as job_name,
         j.licensed_user_key,
         j.groupname,
         j.queues,
         j.working_directory as job_working_directory,
         j.container_image,
         j.init_container_image,
         j.host,
         j.placement_constraints,
         j.mounts,
         j.config,
         j.resource_limits,
         j.status,
         j.status_message,
         j.status_code,
         j.exit_code,
         j.created_timestamp,
         j.running_timestamp,
         j.terminated_timestamp,
         j.last_state_updated_timestamp,
         j.command,
         j.exe,
         j.args,
         j.stdin,
         j.tags,
         j.environment,
         j.submission_timestamp,
         j.metadata,
         j.resource_profile,
         j.instance_id
      )";

   // Add FROM clause
   query += R"(
      FROM sessions s
      INNER JOIN jobs j ON s.job_fk = j.job_key
   )";

   // Add WHERE clause if we have conditions
   bool hasStartTime = !filterTimeBegin.is_neg_infinity() && !filterTimeBegin.is_not_a_date_time();
   bool hasStopTime = !filterTimeEnd.is_pos_infinity() && !filterTimeEnd.is_not_a_date_time();
   bool hasUserFilter = licensedUserFk != ALL_USERS;
   
   if (hasStartTime || hasStopTime || hasUserFilter)
   {
      query += " WHERE ";
      
      bool needsAnd = false;
      
      if (hasUserFilter)
      {
         query += "j.licensed_user_key = :licensed_user_key";
         needsAnd = true;
      }
      
      if (hasStartTime)
      {
         if (needsAnd)
            query += " AND ";
         query += "j.terminated_timestamp >= :start_time";
         needsAnd = true;
      }
      
      if (hasStopTime)
      {
         if (needsAnd)
            query += " AND ";
         query += "j.terminated_timestamp <= :stop_time";
      }
   }

   query += " ORDER BY j.terminated_timestamp DESC";

   // Create the database query with parameters
   core::database::Query dbQuery = dbConnection_->query(query);
   
   // Declare time strings outside if blocks to ensure proper lifetime for SOCI binding
   std::string startTimeStr;
   std::string stopTimeStr;
   
   // Add user filter parameter if needed
   if (hasUserFilter)
   {
      dbQuery = dbQuery.withInput(licensedUserFk, "licensed_user_key");
      LOG_INFO_MESSAGE("Query licensed_user_key parameter: " + std::to_string(licensedUserFk));
   }
   
   // Add time parameters if needed
   if (hasStartTime)
   {
      startTimeStr = boost::posix_time::to_iso_string(filterTimeBegin);
      dbQuery = dbQuery.withInput(startTimeStr, "start_time");
      LOG_INFO_MESSAGE("Query start time parameter: " + startTimeStr);
   }
   
   if (hasStopTime)
   {
      stopTimeStr = boost::posix_time::to_iso_string(filterTimeEnd);
      dbQuery = dbQuery.withInput(stopTimeStr, "stop_time");
      LOG_INFO_MESSAGE("Query stop time parameter: " + stopTimeStr);
   }

   LOG_INFO_MESSAGE("Executing query: " + query);

   // Execute the query
   core::database::Rowset rowset;
   core::Error error = dbConnection_->execute(dbQuery, rowset);
   if (error)
      return error;

   for (auto it = rowset.begin(); it != rowset.end(); ++it)
   {
      // Create session record
      SessionRecord sessionRecord;
      sessionRecord.sessionKey_ = -1; // Auto-incrementing key, not retrieved from audit DB
      
      // Extract session fields
      if (error = rowset.getValue<std::string>(it, "id", &sessionRecord.id_)) { return error; }
      if (error = rowset.getValue<int>(it, "job_fk", &sessionRecord.jobFK_)) { return error; }
      if (error = rowset.getValue<std::string>(it, "workbench", &sessionRecord.workbench_)) { return error; }
      if (error = rowset.getISO8601StrValue(it, "last_used_timestamp", &sessionRecord.lastUsedTimestampUTC_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "r_version", &sessionRecord.rVersion_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "r_version_label", &sessionRecord.rVersionLabel_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "r_version_home", &sessionRecord.rVersionHome_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "project", &sessionRecord.project_)) { return error; }
      if (error = rowset.getValue<std::string>(it, "label", &sessionRecord.displayLabel_)) { return error; }
      if (error = rowset.getBoolStrValue(it, "is_save_prompt_required", &sessionRecord.isSavePromptRequired_)) { return error; }
      if (error = rowset.getBoolStrValue(it, "is_executing", &sessionRecord.isExecuting_)) { return error; }
      if (error = rowset.getBoolStrValue(it, "is_running", &sessionRecord.isRunning_)) { return error; }
      if (error = rowset.getBoolStrValue(it, "is_initial", &sessionRecord.isInitial_)) { return error; }
      if (error = rowset.getISO8601StrValue(it, "last_resumed_timestamp", &sessionRecord.lastResumedTimestampUTC_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "blocking_suspend", &sessionRecord.blockingSuspend_)) { return error; }
      if (error = rowset.getISO8601StrValue(it, "suspend_timestamp", &sessionRecord.suspendTimestampUTC_)) { return error; }
      
      // Create job record
      JobRecord jobRecord;
      jobRecord.jobKey_ = sessionRecord.jobFK_; // Auto-incrementing key, not retrieved from audit DB
      
      // Extract job fields
      if (error = rowset.getValue<std::string>(it, "job_id", &jobRecord.id_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "cluster", &jobRecord.cluster_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "job_name", &jobRecord.jobName_)) { return error; }
      if (error = rowset.getValue<int>(it, "licensed_user_key", &jobRecord.licensed_user_key_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "groupname", &jobRecord.groupName_)) { return error; }
      if (error = rowset.getJSONStrValue(it, "queues", &jobRecord.queues_)) { return error; }
      if (error = rowset.getFilepathStrValue(it, "job_working_directory", &jobRecord.workingDirectory_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "container_image", &jobRecord.containerImage_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "init_container_image", &jobRecord.initContainerImage_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "host", &jobRecord.host_)) { return error; }
      if (error = rowset.getJSONStrValue(it, "placement_constraints", &jobRecord.placementConstraints_)) { return error; }
      if (error = rowset.getJSONStrValue(it, "mounts", &jobRecord.mounts_)) { return error; }
      if (error = rowset.getJSONStrValue(it, "config", &jobRecord.config_)) { return error; }
      if (error = rowset.getJSONStrValue(it, "resource_limits", &jobRecord.resourceLimits_)) { return error; }
      if (error = rowset.getValue<std::string>(it, "status", &jobRecord.status_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "status_message", &jobRecord.statusMessage_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "status_code", &jobRecord.statusCode_)) { return error; }
      if (error = rowset.getValue<int>(it, "exit_code", &jobRecord.exitCode_)) { return error; }
      if (error = rowset.getISO8601StrValue(it, "created_timestamp", &jobRecord.createdTimestampUTC_)) { return error; }
      if (error = rowset.getISO8601StrValue(it, "running_timestamp", &jobRecord.runningTimestampUTC_)) { return error; }
      if (error = rowset.getISO8601StrValue(it, "terminated_timestamp", &jobRecord.terminatedTimestampUTC_)) { return error; }
      if (error = rowset.getISO8601StrValue(it, "last_state_updated_timestamp", &jobRecord.lastStateUpdatedTimestampUTC_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "command", &jobRecord.command_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "exe", &jobRecord.executable_)) { return error; }
      if (error = rowset.getJSONStrValue(it, "args", &jobRecord.args_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "stdin", &jobRecord.stdin_)) { return error; }
      if (error = rowset.getJSONStrValue(it, "tags", &jobRecord.tags_)) { return error; }
      if (error = rowset.getJSONStrValue(it, "environment", &jobRecord.environment_)) { return error; }
      if (error = rowset.getISO8601StrValue(it, "submission_timestamp", &jobRecord.submissionTimestampUTC_)) { return error; }
      if (error = rowset.getJSONStrValue(it, "metadata", &jobRecord.metaData_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "resource_profile", &jobRecord.resourceProfile_)) { return error; }
      if (error = rowset.getOptionalValue<std::string>(it, "instance_id", &jobRecord.instanceId_)) { return error; }
      
      // Add records to output vector as pairs, using move semantics for efficiency
      records.emplace_back(std::move(sessionRecord), std::move(jobRecord));
   }
   return core::Success();
}

void DefaultInternalDBToAuditDBSessionRecordTransform::operator() (
   const DefaultInternalDBSessionPolicy::SessionRecord& internalDBSessionRecord,
   std::string_view jobId, std::string_view status, int exitCode, boost::posix_time::ptime terminatedTimestampUTC,
   DefaultAuditDBSessionPolicy::JobRecord * auditDBJobRecord,
   DefaultAuditDBSessionPolicy::SessionRecord * auditDBSessionRecord) const
{
   if (!auditDBJobRecord)
   {
      LOG_ERROR_MESSAGE("Invalid parameter - auditDBJobRecord pointer is null");
      return;
   }
   *auditDBJobRecord = DefaultAuditDBSessionPolicy::JobRecord{};
   auditDBJobRecord->jobKey_ = -1;

   if (!auditDBSessionRecord)
   {
      LOG_ERROR_MESSAGE("Invalid parameter - auditDBSessionRecord pointer is null");
      return;
   }
   *auditDBSessionRecord = DefaultAuditDBSessionPolicy::SessionRecord{};
   auditDBSessionRecord->sessionKey_ = -1;

   // Fill out the job with all the NOT NULL fields
   auditDBJobRecord->id_ = jobId;
   auditDBJobRecord->licensed_user_key_ = internalDBSessionRecord.userFK_;
   auditDBJobRecord->status_ = status;
   auditDBJobRecord->exitCode_ = exitCode;
   auditDBJobRecord->terminatedTimestampUTC_ = terminatedTimestampUTC;
   auditDBJobRecord->lastStateUpdatedTimestampUTC_ = terminatedTimestampUTC;

   // Fill out the job with fields that were in the internal DB session record
   // The audit db is more normalized than the internal db, and the internal db has no jobs table currently
   auditDBJobRecord->workingDirectory_ = internalDBSessionRecord.workingDirectory_;
   auditDBJobRecord->createdTimestampUTC_ = internalDBSessionRecord.createdTimestampUTC_;
   auditDBJobRecord->runningTimestampUTC_ = internalDBSessionRecord.runningTimestampUTC_;

   // Fill out the job with any fields we can from the launch params
   // TODO - Not all of the fields were present in dev testing launch params json as expected.
   //        We will have to determine if the rest of the fields are available and from where

   // The readObject function used in the json implementation does not behave the way it should
   // See rstudio #16250
   // Therefore we will use an uninitialized boost::optional for each of these calls and copy, rather than the structure's members directly
   // TODO - Change this to use the structures data members after that ticket is done.
   boost::optional<std::string> optionalString;
   core::Error error = core::json::getOptionalParam(internalDBSessionRecord.launchParamsJson_, "cluster", &optionalString);
   optionalString.has_value() ? auditDBJobRecord->cluster_ = optionalString : auditDBJobRecord->cluster_ = boost::none;
   if (error)
   {
      LOG_WARNING_MESSAGE("Failed to get cluster from launch params json. Error: " + error.getMessage());
   }
  
   optionalString = boost::none;
   error = core::json::getOptionalParam(internalDBSessionRecord.launchParamsJson_, "container_image", &optionalString);
   optionalString.has_value() ? auditDBJobRecord->containerImage_ = optionalString : auditDBJobRecord->containerImage_ = boost::none;
   if (error)
   {
      LOG_WARNING_MESSAGE("Failed to get container_image from launch params json. Error: " + error.getMessage());
   }

   optionalString = boost::none;
   error = core::json::getOptionalParam(internalDBSessionRecord.launchParamsJson_, "name", &optionalString);
   optionalString.has_value() ? auditDBJobRecord->jobName_ = optionalString : auditDBJobRecord->jobName_ = boost::none;
   if (error)
   {
      LOG_WARNING_MESSAGE("Failed to get name from launch params json. Error: " + error.getMessage());
   }

   boost::optional<core::json::Array> optionalJsonArray;
   error = core::json::getOptionalParam(internalDBSessionRecord.launchParamsJson_, "placement_constraints", &optionalJsonArray);
   if( optionalJsonArray.has_value() )
   {
      auditDBJobRecord->placementConstraints_ = std::move(optionalJsonArray);
   }
   else
   {
      auditDBJobRecord->placementConstraints_ = boost::none;
   }
   if (error)
   {
      LOG_WARNING_MESSAGE("Failed to get placement_constraints from launch params json. Error: " + error.getMessage());
   }

   optionalJsonArray = boost::none;
   error = core::json::getOptionalParam(internalDBSessionRecord.launchParamsJson_, "resource_limits", &optionalJsonArray);
   if( optionalJsonArray.has_value() )
   {
      auditDBJobRecord->resourceLimits_ = std::move(optionalJsonArray);
   }
   else
   {
      auditDBJobRecord->resourceLimits_ = boost::none;
   }
   if (error)
   {
      LOG_WARNING_MESSAGE("Failed to get resource_limits from launch params json. Error: " + error.getMessage());
   }

   optionalJsonArray = boost::none;
   error = core::json::getOptionalParam(internalDBSessionRecord.launchParamsJson_, "queues", &optionalJsonArray);
   if( optionalJsonArray.has_value() )
   {
      auditDBJobRecord->queues_ = std::move(optionalJsonArray);
   }
   else
   {
      auditDBJobRecord->queues_ = boost::none;
   }
   if (error)
   {
      LOG_WARNING_MESSAGE("Failed to get queues from launch params json. Error: " + error.getMessage());
   }

   // Transform the internal DB session record into the audit DB session record
   auditDBSessionRecord->id_ = internalDBSessionRecord.sessionId_;
   auditDBSessionRecord->jobFK_ = auditDBJobRecord->jobKey_;
   auditDBSessionRecord->workbench_ = internalDBSessionRecord.workbench_;
   auditDBSessionRecord->lastUsedTimestampUTC_ = internalDBSessionRecord.lastUsedTimestampUTC_;
   auditDBSessionRecord->rVersion_ = internalDBSessionRecord.rVersion_;
   auditDBSessionRecord->rVersionLabel_ = internalDBSessionRecord.rVersionLabel_;
   auditDBSessionRecord->rVersionHome_ = internalDBSessionRecord.rVersionHome_;
   auditDBSessionRecord->project_ = internalDBSessionRecord.project_;
   auditDBSessionRecord->displayLabel_ = internalDBSessionRecord.displayLabel_;
   auditDBSessionRecord->isSavePromptRequired_ = internalDBSessionRecord.isSavePromptRequired_;
   auditDBSessionRecord->isExecuting_ = internalDBSessionRecord.isExecuting_;
   auditDBSessionRecord->isRunning_ = false;                                                // If we are terminated, we ain't running
   auditDBSessionRecord->isInitial_ = internalDBSessionRecord.isInitial_;
   auditDBSessionRecord->lastResumedTimestampUTC_ = internalDBSessionRecord.lastResumedTimestampUTC_;
   auditDBSessionRecord->blockingSuspend_ = internalDBSessionRecord.blockingSuspend_;
   auditDBSessionRecord->suspendTimestampUTC_ = internalDBSessionRecord.suspendTimestampUTC_;
}


core::Result<std::unique_ptr<DBSessionsStoragePolicy<DefaultInternalDBSessionPolicy, 
                                                     DefaultAuditDBSessionPolicy,
                                                     DefaultInternalDBToAuditDBSessionRecordTransform>>> 
CreateDBSessionPolicy()
{
   boost::shared_ptr<rstudio::core::database::IConnection> internalDbConnection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &internalDbConnection))
   {
      core::Error error(boost::system::errc::not_connected, "Timed out while attempting to get database connection", ERROR_LOCATION);
      return core::Unexpected(error);
   }

   boost::shared_ptr<DefaultAuditDBSessionPolicy> auditDBSessionPolicy = nullptr;
   if (server_core::database::audit::isEnabled())
   {
      boost::shared_ptr<rstudio::core::database::IConnection> auditDBConnection;  
      core::Error error = server_core::database::audit::getConnection(&auditDBConnection);
      if (error)
      {
         return core::Unexpected(error);
      }

      auditDBSessionPolicy = boost::make_shared<DefaultAuditDBSessionPolicy>(auditDBConnection);
   }

   return std::make_unique<DBSessionsStoragePolicy<DefaultInternalDBSessionPolicy,
                                                   DefaultAuditDBSessionPolicy,
                                                   DefaultInternalDBToAuditDBSessionRecordTransform>>(
      boost::make_shared<DefaultInternalDBSessionPolicy>(internalDbConnection),
      auditDBSessionPolicy,
      DefaultInternalDBToAuditDBSessionRecordTransform{});   // Move semantics
}

} // namespace storage
} // namespace server
} // namespace rstudio