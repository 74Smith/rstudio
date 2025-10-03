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
#include <core/collection/LruCache.hpp>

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

namespace {

core::collection::LruCache<std::string, int> s_usernameToKeyCache(2000);

bool isTerminalJobStatus(const std::string& status)
{
   return rstudio::job_launcher::impls::Job::Status::isTerminal(std::string(status));
}

const std::string trueAsString_ = "1";
const std::string falseAsString_ = "0";

core::Error saveAuditJobRecord(const storage::AuditJobRecord & jobRecord, size_t * numAffectedRows, int * jobKey)
{
   using namespace storage;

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


   boost::shared_ptr<rstudio::core::database::IConnection> auditDBConnection;  
   core::Error error = server_core::database::audit::getConnection(&auditDBConnection);
   if (error)
      return error;

   core::database::Query query = auditDBConnection->query(statement)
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

   error = auditDBConnection->execute(query);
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

      core::database::Query query = auditDBConnection->query(statement)
         .withInput(jobRecord.id_, "id")
         .withOutput(*jobKey);

      core::Error error = auditDBConnection->execute(query);
      if (error)
         return error;
   }

   return core::Success();
}

core::Error saveAuditSessionRecord(const storage::AuditSessionRecord & sessionRecord, size_t * numAffectedRows, int * sessionKey)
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


   boost::shared_ptr<rstudio::core::database::IConnection> auditDBConnection;  
   core::Error error = server_core::database::audit::getConnection(&auditDBConnection);
   if (error)
      return error;
   
   core::database::Query query = auditDBConnection->query(statement)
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

   error = auditDBConnection->execute(query);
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


      core::database::Query query = auditDBConnection->query(statement)
         .withInput(sessionRecord.id_, "id")
         .withOutput(*sessionKey);

      core::Error error = auditDBConnection->execute(query);
      if (error)
         return error;
   }

   return core::Success();
}

core::Error getKeyForLicensedUsersTable(boost::shared_ptr<core::database::IConnection> dbConnection,
                                        core::system::UidType userId, const std::string& username, int * licensedUserKey)
{
   int userKey;
   if (s_usernameToKeyCache.get(username, &userKey))
   {
       *licensedUserKey = userKey;
       return core::Success();
   }

   // Do the query
   core::database::Rowset rows;
   core::database::Query userQuery = dbConnection->query("SELECT id FROM licensed_users WHERE user_id = :user_id AND (user_name = :user_name OR posix_name = :user_name)")
      .withInput(userId, "user_id")
      .withInput(username, "user_name");

   core::Error error = dbConnection->execute(userQuery, rows);
   if (error)
      return error;

   // SOCI doesn't offer us a RowSet::empty, `count`, or `size` method, so we have to compare iterators
   auto firstRow = rows.begin();
   if (firstRow == rows.end())
   {
      return core::Error(boost::system::errc::invalid_argument, "User not found in database. Username: " + username + 
         ", User ID: " + std::to_string(userId), ERROR_LOCATION);
   }

   auto secondRow = firstRow;
   ++secondRow;
   if (secondRow != rows.end())
   {
      return core::Error(boost::system::errc::invalid_argument, "Multiple users found in database. Username: " + username + 
         ", User ID: " + std::to_string(userId), ERROR_LOCATION);
   }

   *licensedUserKey = firstRow->get<int>("id", -1);
   if (*licensedUserKey == -1)
   {
      // This should never happen unless the DB wrapper, SOCI library, or schema changes
      return core::Error(boost::system::errc::invalid_argument, "ID for row in licensed_users was not a valid integer. Username: " + username + 
         ", User ID: " + std::to_string(userId), ERROR_LOCATION);
   }

   s_usernameToKeyCache.insert(username, *licensedUserKey);

   return core::Success();
}


}

namespace storage {

core::Error recordSessionLaunch(const std::string& inputSessionId, core::system::UidType userId, const std::string& username,
                                const std::string& workbench, const std::string& project, const core::FilePath& workingDir,
                                const std::string& displayLabel, const core::json::Object & launchParamsJson, size_t * numAffectedRows)
{
   if (numAffectedRows)
      *numAffectedRows = 0;

   std::string sessionId(inputSessionId);
   if (sessionId.size() != 8) // Length of short session id
   {
      // Perhaps the caller passed in the long SessionScope id rather than the shorter session id
      if (sessionId.size() == 24)
         sessionId = sessionId.substr(16, 8);
      else
         return core::Error(boost::system::errc::invalid_argument, "Session ID is expected to be 8 characters long.", ERROR_LOCATION);
   }

   // The SOCI library we are currently using will not accept std::string_view, const char *, or char *. It only accepts std::string for text 
   // fields. Not only that, but the string has to have a lifetime that outlasts, both the query and the execution, so making temporary 
   // strings in our wrapper of the library won't work either. Therefore, we will convert here and hope SOCI updates in the future, such that
   // this will be the only location needing edits when they do.

   // These are params that need to be transformed
   std::string workingDirAsString = workingDir.getAbsolutePath();
   std::replace(workingDirAsString.begin(), workingDirAsString.end(), '\\', '/');

   // TODO - The JSON here is not consistant, in that, it sometimes uses an empty string and sometimes just omits the field.
   //        For example container_image appears as \"\". For now, we are taking what we are given.
   const std::string launchParams = launchParamsJson.write();

   // These are values that were not passed in as params which we will set according to a launching context
   const std::string createdTime = core::safe_convert::numberToString(core::date_time::millisecondsSinceEpoch());
   const std::string lastUsedTime = createdTime;
   const std::string lastStateUpdatedTime = createdTime;

   // The following fields are populated by the session later:
   // r_version
   // r_version_label
   // r_version_home
   // save_prompt_required

   boost::shared_ptr<core::database::IConnection> dbConnection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &dbConnection))
      return systemError(boost::system::errc::timed_out, "database connection timed out", ERROR_LOCATION);

   // We must get the Foreign Key for the user from licensed_users
   int licensedUserFK = -1;
   core::Error error = getKeyForLicensedUsersTable(dbConnection, userId, username, &licensedUserFK);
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
      "   SELECT 1 FROM active_session_metadata WHERE session_id = :session_id AND user_id = :user_id2"
      ")";

   core::database::Query query = dbConnection->query(statement)
      .withInput(sessionId, "session_id")
      .withInput(licensedUserFK, "user_id")
      .withInput(licensedUserFK, "user_id2")
      .withInput(workbench, "workbench")
      .withInput(createdTime, "created")
      .withInput(lastUsedTime, "last_used")
      .withInput(project, "project")
      .withInput(workingDirAsString, "working_directory")
      .withInput(core::r_util::kActivityStateLaunching, "activity_state")
      .withInput(displayLabel, "label")
      .withInput(launchParams, "launch_parameters")
      .withInput(falseAsString_, "save_prompt_required")
      .withInput(falseAsString_, "executing")
      .withInput(falseAsString_, "running")
      .withInput(lastStateUpdatedTime, "last_state_updated")
      .withInput(trueAsString_, "initial");

   error = dbConnection->execute(query);
   if (error)
      return error;

   size_t numRows = query.getAffectedRows();
   if (numRows == 1)
       LOG_DEBUG_MESSAGE("Inserted session metadata for: " + sessionId + ":" + username + " activity_state: launching");
   // We might be resuming an existing session - Need to store the jobId for the last job, and should probably make sure the old
   // job is no longer running before we allow someone to even launch a new session.
   else
   {
      const std::string statement =
         "UPDATE active_session_metadata SET created = :created, last_used = :last_used, project = :project, " 
         "working_directory = :working_directory, activity_state = :activity_state, label = :label, launch_parameters = :launch_parameters, " 
         "save_prompt_required = :save_prompt_required, executing = :executing, running = :running, "
         "last_state_updated = :last_state_updated, initial = :initial WHERE session_id = :session_id AND user_id = :user_id";
      
      core::database::Query query = dbConnection->query(statement)
         .withInput(sessionId, "session_id")
         .withInput(licensedUserFK, "user_id")
         .withInput(createdTime, "created")
         .withInput(lastUsedTime, "last_used")
         .withInput(project, "project")
         .withInput(workingDirAsString, "working_directory")
         .withInput(core::r_util::kActivityStateLaunching, "activity_state")
         .withInput(displayLabel, "label")
         .withInput(launchParams, "launch_parameters")
         .withInput(falseAsString_, "save_prompt_required")
         .withInput(falseAsString_, "executing")
         .withInput(falseAsString_, "running")
         .withInput(lastStateUpdatedTime, "last_state_updated")
         .withInput(trueAsString_, "initial");

      error = dbConnection->execute(query);
      if (error)
         return error;
      numRows = query.getAffectedRows();
      if (numRows == 0)
         LOG_ERROR_MESSAGE("Failed to update active_session_metadata when relaunching an existing session: " + sessionId + ":" + username);
      else
         LOG_DEBUG_MESSAGE("Updated session metadata for new job: " + sessionId + ":" + username + " activity_state: launching");
   }

   if (numAffectedRows)
      *numAffectedRows = numRows;

   return core::Success();
}


core::Error recordSessionTerminated(const std::string& sessionId, const std::string& username, const std::string& jobId,
                                    const std::string& status, int exitCode, bool* pSessionTerminated)
{
   if ( !isTerminalJobStatus(status) )
   {
      return core::Error(boost::system::errc::invalid_argument, "Cannot record termination of session " + sessionId + ". Non-terminal status of " +
                         std::string(status) + " was given.", ERROR_LOCATION);
   }

   std::string terminatedState = exitCode == 0 ? core::r_util::kActivityStateFinished : core::r_util::kActivityStateFailed;
   size_t numAffectedRows = 0;
   bool removeActiveSession = false;
   bool terminatedSession = false;
   *pSessionTerminated = false;

   // First check for a session that has been explicitly shutdown - i.e. removing the row
   core::Error error = recordSessionStateChange(sessionId, username, terminatedState,
                                                core::r_util::kActivityStateShuttingDown,
                                                core::r_util::kActivityStateShuttingDown,
                                                core::r_util::kActivityStateShuttingDown,
                                                core::r_util::kActivityStateShuttingDown, &numAffectedRows);
   if (error)
       return error;

   if (numAffectedRows == 0)
   {
      core::Error error = recordSessionStateChange(sessionId, username, terminatedState,
                                                   core::r_util::kActivityStateLaunching,
                                                   core::r_util::kActivityStatePending,
                                                   core::r_util::kActivityStateStarting,
                                                   core::r_util::kActivityStateRunning, &numAffectedRows);
         
      if (error)
         return error;

      if (numAffectedRows == 1)
      {
         terminatedSession = true;
         *pSessionTerminated = true;
         removeActiveSession = exitCode == 0; // Always remove a successful exit

         if (removeActiveSession)
         {
            LOG_DEBUG_MESSAGE("Session: " + sessionId + ":" + username + " session exited with success - removing session record");
         }
         else
         {
            LOG_DEBUG_MESSAGE("Session: " + sessionId + ":" + username + " session exited with error code: " + std::to_string(exitCode) + " - keeping session record");
         }
      }
      else
         LOG_DEBUG_MESSAGE("Session: " + sessionId + ":" + username + " job is terminated but did not update activity_state from: " + getSessionActivityState(sessionId, username));
   }
   else
   {
      removeActiveSession = true;
      terminatedSession = true;
      *pSessionTerminated = true;
   }

   // If this call above moved the session to a terminated state, it's time to record the session to the history table
   if (terminatedSession)
   {
      // Now that we know we are the node that updated the job's status to a terminal state
      // record the session to the audit db and delete the record - in that order
      error = recordSessionToAuditDB(sessionId, username, jobId, terminatedState, exitCode); 
      if (error)
         LOG_ERROR(error);
   }

   if (removeActiveSession)
   {
      size_t numDeletedRows = 0;
      core::Error error = deleteActiveSessionRecord(sessionId, &numDeletedRows);
      if (error)
      {
         error.addProperty("description", "Deleting row for session that was shutdown");
         error.addProperty("state", terminatedState);
         return error;
      }
      if (numDeletedRows == 1)
         LOG_DEBUG_MESSAGE("Removed row for sessionId: " + sessionId + ":" + username + " in activity_state: " + terminatedState);
      else
         LOG_DEBUG_MESSAGE("Unable to remove row for sessionId: " + sessionId + ":" + username + " in activity_state: " + terminatedState);
   }

   return core::Success();
}

// This has to be called right after one workbench node has transitioned a session to its final state. It reads the active session in that
// state so needs to be called before the active_session_metadata row is removed
core::Error recordSessionToAuditDB(const std::string& sessionId, const std::string& username, const std::string& jobId, const std::string& status, int exitCode) 
{
   if (server_core::database::audit::isEnabled())
   {
      // Get the session record from the internal database
      ActiveSessionRecord activeSessionRecord;
      core::Error error = getActiveSessionRecord(sessionId, &activeSessionRecord);
      if (error)
         return error;

      // Transform the record to params the audit database policy will accept
      storage::AuditJobRecord auditDBJobRecord;
      AuditSessionRecord auditDBSessionRecord;
      boost::posix_time::ptime terminatedTimestampUTC = boost::posix_time::second_clock::universal_time();

      transformActiveSessionToAuditDB(activeSessionRecord, jobId, status, exitCode, terminatedTimestampUTC, &auditDBJobRecord, &auditDBSessionRecord);

      // Record the job in the audit database
      size_t numRowsAffected = 0;
      int jobKey = -1;
      error = saveAuditJobRecord(auditDBJobRecord, &numRowsAffected, &jobKey);
      if (error)
         return error;

      auditDBJobRecord.jobKey_ = jobKey;
      auditDBSessionRecord.jobFK_ = jobKey;

      // Record the session record in the audit database
      int sessionKey = -1;
      error = saveAuditSessionRecord(auditDBSessionRecord, &numRowsAffected, &sessionKey);
      if (error)
         return error;
   }
   else
   {
      LOG_DEBUG_MESSAGE("Audit database is not enabled - not recording job and session history for: " + std::string(sessionId) + " and: " + std::string(jobId));
   }
   return core::Success();
}

core::Error recordSessionStateChange(const std::string& inputSessionId, const std::string& username,
                                     const std::string& newState,
                                     const std::string& prevState1, const std::string& prevState2,
                                     const std::string& prevState3, const std::string& prevState4,
                                     size_t * numAffectedRows)
{
   if (numAffectedRows)
      *numAffectedRows = 0;

   std::string sessionId(inputSessionId);
   if (sessionId.size() != 8) // Length of short session id
   {
      // Perhaps the caller passed in the long SessionScope id rather than the shorter session id
      if (sessionId.size() == 24)
         sessionId = sessionId.substr(16, 8);
      else
         return core::Error(boost::system::errc::invalid_argument, "Session ID is expected to be 8 characters long.", ERROR_LOCATION);
   }

   // We must get the Foreign Key for the user from licensed_users
   int licensedUserFK = -1;
   core::Error error = getLicensedUserKeyForUsername(username, licensedUserFK);
   if (error)
      return error;

   const std::string lastUsedTime = core::safe_convert::numberToString(core::date_time::millisecondsSinceEpoch());
   const std::string lastStateUpdatedTime = lastUsedTime;

   boost::shared_ptr<core::database::IConnection> dbConnection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &dbConnection))
      return systemError(boost::system::errc::timed_out, "database connection timed out", ERROR_LOCATION);

   core::database::Query query = dbConnection->query("UPDATE active_session_metadata SET "
      "activity_state = :new_state, "
      "last_used = :last_used, "
      "last_state_updated = :last_state_updated "
      "WHERE session_id = :session_id AND user_id = :user_id AND activity_state IN ( :prev_state1, :prev_state2, :prev_state3, :prev_state4 )")
      .withInput(newState, "new_state")
      .withInput(lastUsedTime, "last_used")
      .withInput(lastStateUpdatedTime, "last_state_updated")
      .withInput(sessionId, "session_id")
      .withInput(licensedUserFK, "user_id")
      .withInput(prevState1, "prev_state1")
      .withInput(prevState2, "prev_state2")
      .withInput(prevState3, "prev_state3")
      .withInput(prevState4, "prev_state4");

   error = dbConnection->execute(query);
   if (error)
      return error;

   if (numAffectedRows)
      *numAffectedRows = query.getAffectedRows();

   return core::Success();
}

core::Error recordSessionRunning(const std::string& inputSessionId, const std::string& username, size_t * numAffectedRows)
{
   if (numAffectedRows)
      *numAffectedRows = 0;

   std::string sessionId(inputSessionId);
   if (sessionId.size() != 8) // Length of short session id
   {
      // Perhaps the caller passed in the long SessionScope id rather than the shorter session id
      if (sessionId.size() == 24)
         sessionId = sessionId.substr(16, 8);
      else
         return core::Error(boost::system::errc::invalid_argument, "Session ID is expected to be 8 characters long.", ERROR_LOCATION);
   }

   const std::string runningStateTimestamp = boost::posix_time::to_iso_string(boost::posix_time::microsec_clock::universal_time());
   const std::string lastUsedTime = core::safe_convert::numberToString(core::date_time::millisecondsSinceEpoch());
   const std::string lastStateUpdatedTime = lastUsedTime;

   boost::shared_ptr<core::database::IConnection> dbConnection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &dbConnection))
      return systemError(boost::system::errc::timed_out, "database connection timed out", ERROR_LOCATION);

   core::database::Query query = dbConnection->query("UPDATE active_session_metadata SET "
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
      .withInput(sessionId, "session_id")
      .withInput(core::r_util::kActivityStateLaunching, "launching_state")
      .withInput(core::r_util::kActivityStatePending, "pending_state");

   core::Error error = dbConnection->execute(query);
   if (error)
      return error;

   size_t numRows = query.getAffectedRows();
   if (numRows == 1)
   {
      LOG_DEBUG_MESSAGE("Session: " + sessionId + ":" + username + " activity_state now: running");
   }
   else
   {
      LOG_DEBUG_MESSAGE("Session: " + sessionId + ":" + username + " activity_state did not change to running - remains: " + getSessionActivityState(sessionId, username));
   }
   if (numAffectedRows)
      *numAffectedRows = numRows;

   return core::Success();
}

core::Error getActiveSessionRecord(const std::string& inputSessionId, ActiveSessionRecord * sessionRecord)
{
   std::string sessionId(inputSessionId);
   if (sessionId.size() != 8) // Length of short session id
   {
      // Perhaps the caller passed in the long SessionScope id rather than the shorter session id
      if (sessionId.size() == 24)
         sessionRecord->sessionId_ = sessionId.substr(16, 8);
      else
         return core::Error(boost::system::errc::invalid_argument, "Session ID is expected to be 8 characters long.", ERROR_LOCATION);
   }
   sessionRecord->sessionId_ = sessionId;

   boost::shared_ptr<core::database::IConnection> dbConnection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &dbConnection))
      return systemError(boost::system::errc::timed_out, "database connection timed out", ERROR_LOCATION);

   core::database::Query query = dbConnection->query("SELECT user_id, workbench, created, running_timestamp, last_used, r_version, r_version_label, r_version_home, "
      "project, working_directory, activity_state, label, launch_parameters, save_prompt_required, executing, running, last_state_updated, initial, last_resumed, "
      "blocking_suspend, suspend_timestamp FROM active_session_metadata WHERE session_id = :session_id")
      .withInput(sessionRecord->sessionId_, "session_id");

   core::database::Rowset rows;
   core::Error error = dbConnection->execute(query, rows);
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

   if ((error = rows.getValue<int>(firstRow, "user_id", &(sessionRecord->userFK_)))) { return error;}
   if ((error = rows.getValue<std::string>(firstRow, "workbench", &(sessionRecord->workbench_)))) { return error; }
   if ((error = rows.getMillisecondSinceEpochStrValue(firstRow, "created", &(sessionRecord->createdTimestampUTC_)))) { return error; }
   if ((error = rows.getISO8601StrValue(firstRow, "running_timestamp", &(sessionRecord->runningTimestampUTC_)))) { return error; }
   if ((error = rows.getMillisecondSinceEpochStrValue(firstRow, "last_used", &(sessionRecord->lastUsedTimestampUTC_)))) { return error; }
   if ((error = rows.getOptionalValue<std::string>(firstRow, "r_version", &(sessionRecord->rVersion_)))) { return error; }
   if ((error = rows.getOptionalValue<std::string>(firstRow, "r_version_label", &(sessionRecord->rVersionLabel_)))) { return error; }
   if ((error = rows.getOptionalValue<std::string>(firstRow, "r_version_home", &(sessionRecord->rVersionHome_)))) { return error; }
   if ((error = rows.getOptionalValue<std::string>(firstRow, "project", &(sessionRecord->project_)))) { return error; }
   if ((error = rows.getFilepathStrValue(firstRow, "working_directory", &(sessionRecord->workingDirectory_)))) { return error; }
   if ((error = rows.getValue<std::string>(firstRow, "activity_state", &(sessionRecord->activityState_)))) { return error; }
   if ((error = rows.getValue<std::string>(firstRow, "label", &(sessionRecord->displayLabel_)))) { return error; }
   if ((error = rows.getJSONStrValue(firstRow, "launch_parameters", &(sessionRecord->launchParamsJson_)))) { return error; }
   if ((error = rows.getBoolStrValue(firstRow, "save_prompt_required", &(sessionRecord->isSavePromptRequired_)))) { return error; }
   if ((error = rows.getBoolStrValue(firstRow, "executing", &(sessionRecord->isExecuting_)))) { return error; }
   if ((error = rows.getBoolStrValue(firstRow, "running", &(sessionRecord->isRunning_)))) { return error; }
   if ((error = rows.getMillisecondSinceEpochStrValue(firstRow, "last_state_updated", &(sessionRecord->lastStateUpdatedTimestampUTC_)))) { return error; }
   if ((error = rows.getBoolStrValue(firstRow, "initial", &(sessionRecord->isInitial_)))) { return error; }
   if ((error = rows.getISO8601StrValue(firstRow, "last_resumed", &(sessionRecord->lastResumedTimestampUTC_)))) { return error; }
   if ((error = rows.getOptionalValue<std::string>(firstRow, "blocking_suspend", &(sessionRecord->blockingSuspend_)))) { return error; }
   if ((error = rows.getISO8601StrValue(firstRow, "suspend_timestamp", &(sessionRecord->suspendTimestampUTC_)))) { return error; }

   return core::Success();
}

core::Error deleteActiveSessionRecord(const std::string& inputSessionId, size_t * numAffectedRows)
{
   std::string sessionId(inputSessionId);
   if (sessionId.size() != 8) // Length of short session id
   {
      // Perhaps the caller passed in the long SessionScope id rather than the shorter session id
      if (sessionId.size() == 24)
         sessionId = sessionId.substr(16, 8);
      else
         return core::Error(boost::system::errc::invalid_argument, "Session ID is expected to be 8 characters long.", ERROR_LOCATION);
   }

   boost::shared_ptr<core::database::IConnection> dbConnection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &dbConnection))
      return systemError(boost::system::errc::timed_out, "database connection timed out", ERROR_LOCATION);

   core::database::Query query = dbConnection->query("DELETE FROM active_session_metadata WHERE session_id = :session_id")
      .withInput(sessionId, "session_id");

   core::Error error = dbConnection->execute(query);
   if (error)
      return error;

   if (numAffectedRows)
      *numAffectedRows = query.getAffectedRows();

   return core::Success();
}

core::Error getLicensedUserKeyForUsername(const std::string& username, int& licensedUserKey)
{
   int userKey;
   if (s_usernameToKeyCache.get(username, &userKey))
   {
       licensedUserKey = userKey;
       return core::Success();
   }

   boost::shared_ptr<core::database::IConnection> dbConnection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &dbConnection))
      return systemError(boost::system::errc::timed_out, "database connection timed out", ERROR_LOCATION);

   core::database::Rowset rows;
   core::database::Query userQuery = dbConnection->query("SELECT id FROM licensed_users WHERE user_name = :user_name OR posix_name = :user_name")
      .withInput(username, "user_name");

   core::Error error = dbConnection->execute(userQuery, rows);
   if (error)
      return error;

   auto firstRow = rows.begin();
   if (firstRow == rows.end())
   {
      return core::Error(boost::system::errc::invalid_argument, "User not found in database for username: " + username, ERROR_LOCATION);
   }

   auto secondRow = firstRow;
   ++secondRow;
   if (secondRow != rows.end())
   {
      return core::Error(boost::system::errc::invalid_argument, "Multiple users found in database for username: " + username, ERROR_LOCATION);
   }

   licensedUserKey = firstRow->get<int>("id", -1);
   if (licensedUserKey == -1)
   {
      // This should never happen unless the DB wrapper, SOCI library, or schema changes
      return core::Error(boost::system::errc::invalid_argument, "ID for row in licensed_users was not a valid integer. Username: " + username, ERROR_LOCATION);
   }

   s_usernameToKeyCache.insert(username, licensedUserKey);

   return core::Success();
}

core::Error getAllLicensedUserKeys(std::unordered_map<int, std::string>& userKeyToUsernameMap)
{
   boost::shared_ptr<core::database::IConnection> dbConnection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &dbConnection))
      return systemError(boost::system::errc::timed_out, "database connection timed out", ERROR_LOCATION);

   core::database::Rowset rows;
   core::database::Query userQuery = dbConnection->query("SELECT id, user_name FROM licensed_users");
   core::Error error = dbConnection->execute(userQuery, rows);
   if (error)
      return error;

   for (const auto& row : rows)
   {
      int userId = row.get<int>("id");
      std::string username = row.get<std::string>("user_name");
      if (username.empty())
      {
         LOG_WARNING_MESSAGE("User name is empty for user id: " + std::to_string(userId) + ". This may indicate a data integrity issue.");
         continue; // Skip this user if the name is empty
      }
      userKeyToUsernameMap[userId] = username;
   }

   return core::Success();
}

core::Error getAllHistoricalSessions(const boost::posix_time::ptime & filterTimeBegin, 
                                     const boost::posix_time::ptime & filterTimeEnd,
                                     std::vector<std::pair<storage::AuditSessionRecord, storage::AuditJobRecord>> & records)
{
   return getHistoricalSessionsForUser(ALL_USERS, filterTimeBegin, filterTimeEnd, records);
}

core::Error getHistoricalSessionsForUser(const int licensedUserFk, const boost::posix_time::ptime& filterTimeBegin,
                                         const boost::posix_time::ptime& filterTimeEnd, 
                                         std::vector<std::pair<storage::AuditSessionRecord, storage::AuditJobRecord>> & records)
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

   boost::shared_ptr<rstudio::core::database::IConnection> auditDBConnection;  
   core::Error error = server_core::database::audit::getConnection(&auditDBConnection);
   if (error)
      return error;

   // Create the database query with parameters
   core::database::Query dbQuery = auditDBConnection->query(query);
   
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
   error = auditDBConnection->execute(dbQuery, rowset);
   if (error)
      return error;

   for (auto it = rowset.begin(); it != rowset.end(); ++it)
   {
      // Create session record
      AuditSessionRecord sessionRecord;
      sessionRecord.sessionKey_ = -1; // Auto-incrementing key, not retrieved from audit DB
      
      // Extract session fields
      if ((error = rowset.getValue<std::string>(it, "id", &sessionRecord.id_))) { return error; }
      if ((error = rowset.getValue<int>(it, "job_fk", &sessionRecord.jobFK_))) { return error; }
      if ((error = rowset.getValue<std::string>(it, "workbench", &sessionRecord.workbench_))) { return error; }
      if ((error = rowset.getISO8601StrValue(it, "last_used_timestamp", &sessionRecord.lastUsedTimestampUTC_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "r_version", &sessionRecord.rVersion_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "r_version_label", &sessionRecord.rVersionLabel_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "r_version_home", &sessionRecord.rVersionHome_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "project", &sessionRecord.project_))) { return error; }
      if ((error = rowset.getValue<std::string>(it, "label", &sessionRecord.displayLabel_))) { return error; }
      if ((error = rowset.getBoolStrValue(it, "is_save_prompt_required", &sessionRecord.isSavePromptRequired_))) { return error; }
      if ((error = rowset.getBoolStrValue(it, "is_executing", &sessionRecord.isExecuting_))) { return error; }
      if ((error = rowset.getBoolStrValue(it, "is_running", &sessionRecord.isRunning_))) { return error; }
      if ((error = rowset.getBoolStrValue(it, "is_initial", &sessionRecord.isInitial_))) { return error; }
      if ((error = rowset.getISO8601StrValue(it, "last_resumed_timestamp", &sessionRecord.lastResumedTimestampUTC_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "blocking_suspend", &sessionRecord.blockingSuspend_))) { return error; }
      if ((error = rowset.getISO8601StrValue(it, "suspend_timestamp", &sessionRecord.suspendTimestampUTC_))) { return error; }
      
      // Create job record
      AuditJobRecord jobRecord;
      jobRecord.jobKey_ = sessionRecord.jobFK_; // Auto-incrementing key, not retrieved from audit DB
      
      // Extract job fields
      if ((error = rowset.getValue<std::string>(it, "job_id", &jobRecord.id_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "cluster", &jobRecord.cluster_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "job_name", &jobRecord.jobName_))) { return error; }
      if ((error = rowset.getValue<int>(it, "licensed_user_key", &jobRecord.licensed_user_key_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "groupname", &jobRecord.groupName_))) { return error; }
      if ((error = rowset.getJSONStrValue(it, "queues", &jobRecord.queues_))) { return error; }
      if ((error = rowset.getFilepathStrValue(it, "job_working_directory", &jobRecord.workingDirectory_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "container_image", &jobRecord.containerImage_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "init_container_image", &jobRecord.initContainerImage_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "host", &jobRecord.host_))) { return error; }
      if ((error = rowset.getJSONStrValue(it, "placement_constraints", &jobRecord.placementConstraints_))) { return error; }
      if ((error = rowset.getJSONStrValue(it, "mounts", &jobRecord.mounts_))) { return error; }
      if ((error = rowset.getJSONStrValue(it, "config", &jobRecord.config_))) { return error; }
      if ((error = rowset.getJSONStrValue(it, "resource_limits", &jobRecord.resourceLimits_))) { return error; }
      if ((error = rowset.getValue<std::string>(it, "status", &jobRecord.status_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "status_message", &jobRecord.statusMessage_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "status_code", &jobRecord.statusCode_))) { return error; }
      if ((error = rowset.getValue<int>(it, "exit_code", &jobRecord.exitCode_))) { return error; }
      if ((error = rowset.getISO8601StrValue(it, "created_timestamp", &jobRecord.createdTimestampUTC_))) { return error; }
      if ((error = rowset.getISO8601StrValue(it, "running_timestamp", &jobRecord.runningTimestampUTC_))) { return error; }
      if ((error = rowset.getISO8601StrValue(it, "terminated_timestamp", &jobRecord.terminatedTimestampUTC_))) { return error; }
      if ((error = rowset.getISO8601StrValue(it, "last_state_updated_timestamp", &jobRecord.lastStateUpdatedTimestampUTC_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "command", &jobRecord.command_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "exe", &jobRecord.executable_))) { return error; }
      if ((error = rowset.getJSONStrValue(it, "args", &jobRecord.args_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "stdin", &jobRecord.stdin_))) { return error; }
      if ((error = rowset.getJSONStrValue(it, "tags", &jobRecord.tags_))) { return error; }
      if ((error = rowset.getJSONStrValue(it, "environment", &jobRecord.environment_))) { return error; }
      if ((error = rowset.getISO8601StrValue(it, "submission_timestamp", &jobRecord.submissionTimestampUTC_))) { return error; }
      if ((error = rowset.getJSONStrValue(it, "metadata", &jobRecord.metaData_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "resource_profile", &jobRecord.resourceProfile_))) { return error; }
      if ((error = rowset.getOptionalValue<std::string>(it, "instance_id", &jobRecord.instanceId_))) { return error; }
      
      // Add records to output vector as pairs, using move semantics for efficiency
      records.emplace_back(std::move(sessionRecord), std::move(jobRecord));
   }
   return core::Success();
}

void transformActiveSessionToAuditDB(
                const ActiveSessionRecord& internalDBSessionRecord,
                const std::string& jobId, const std::string& status,
                int exitCode, boost::posix_time::ptime terminatedTimestampUTC,
                storage::AuditJobRecord *auditDBJobRecord, storage::AuditSessionRecord *auditDBSessionRecord) 
{
   if (!auditDBJobRecord)
   {
      LOG_ERROR_MESSAGE("Invalid parameter - auditDBJobRecord pointer is null");
      return;
   }
   *auditDBJobRecord = AuditJobRecord{};
   auditDBJobRecord->jobKey_ = -1;

   if (!auditDBSessionRecord)
   {
      LOG_ERROR_MESSAGE("Invalid parameter - auditDBSessionRecord pointer is null");
      return;
   }
   *auditDBSessionRecord = AuditSessionRecord{};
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

core::Error setSessionActivityState(const std::string& sessionId, const std::string& username, 
                                    const std::string& newState, const std::string& prevState1, 
                                    const std::string& prevState2, const std::string& prevState3, 
                                    const std::string& prevState4, size_t *pNumAffectedRows)
{
   core::Error error = recordSessionStateChange(sessionId, username, newState, prevState1,
                                                prevState2, prevState3, prevState4, pNumAffectedRows);
   if (error)
      return error;

   if (*pNumAffectedRows == 1)
   {
      LOG_DEBUG_MESSAGE("Session: " + sessionId + ":" + username + " activity_state now: " + newState);
   }
   else
   {
      LOG_DEBUG_MESSAGE("Session: " + sessionId + ":" + username + " activity_state did not change to: " + newState +
                        " remains: " + getSessionActivityState(sessionId, username));
   }

   return core::Success();
}

std::string getSessionActivityState(const std::string& sessionId, const std::string& username) 
{
   boost::shared_ptr<rstudio::core::database::IConnection> connection;

   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &connection))
   {
      LOG_DEBUG_MESSAGE("No db connection for session looking up current activity state: " + sessionId + ": " + username);
      return "<no db connection>";
   }
   
   const std::string statement =
      "SELECT activity_state FROM active_session_metadata asm, licensed_users lu WHERE asm.user_id = lu.id AND asm.session_id = :session_id "
      "AND (lu.user_name = :user_name1 OR lu.posix_name = :user_name2)";
   
   core::database::Query query = connection->query(statement)
      .withInput(sessionId, "session_id")
      .withInput(username, "user_name1")
      .withInput(username, "user_name2");

   core::database::Rowset rows;
   core::Error error = connection->execute(query, rows);
   if (error)
   {
      LOG_DEBUG_MESSAGE("Failed to execute query for looking up activity state: " + error.asString());
      return std::string();
   }

   core::database::RowsetIterator iter = rows.begin();
   if (iter != rows.end())
   {
      std::string activity_state = core::database::getRowStringValue(*iter, "activity_state");
      return activity_state;
   }

   LOG_DEBUG_MESSAGE("No row for session looking up current activity state: " + sessionId + ": " + username);

   return "<no active session>";
}


} // namespace storage
} // namespace server
} // namespace rstudio
