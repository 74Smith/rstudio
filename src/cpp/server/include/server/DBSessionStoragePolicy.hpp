/*
* DBSessionStoragePolicy.hpp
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

#ifndef SERVER_DB_SESSIONS_STORAGE_HPP
#define SERVER_DB_SESSIONS_STORAGE_HPP

#include <optional>
#include <string>
#include <string_view>

#include <boost/date_time/posix_time/posix_time.hpp>
#include <boost/shared_ptr.hpp>

#include <core/Database.hpp>
#include <core/Result.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace core {
namespace json {
   class Array;
}// namespace json
}// namespace core

namespace server_core {
namespace database {
namespace audit {
// Forward declaration for templates to use
bool isEnabled();
} // namespace audit
} // namespace database
} // namespace server_core
namespace server {

/*
* @brief Checks if the job status is terminal
* @details Because job_launcher/job.hpp is in the src directory rather than include, we've got to make out own isTerminal function here,
           so it can be used in our own header file from the templates.
*/
bool isTerminalJobStatus(std::string_view status);

namespace storage {

/*
* @brief Implements a policy of reading and writing data for active sessions to/from the internal database.
*/
class DefaultInternalDBSessionPolicy
{
public:

   /*
   * @brief POD structure containing the columns that make up a row from the active_session_metadata table in the internal database
   */
   struct SessionRecord
   {
      std::string sessionId_;                                                     // Unique session identifier. 8 characters
      int userFK_;                                                                // FK to licensed_users table
      std::string workbench_;                                                     // TODO - Should be an enum with string conversions
      boost::posix_time::ptime createdTimestampUTC_;                              // When the session was created
      boost::optional<boost::posix_time::ptime> runningTimestampUTC_;             // When the session changed to running state
      boost::posix_time::ptime lastUsedTimestampUTC_;                             // When the session was last used
      boost::optional<std::string> rVersion_;                                     // Version of R in use
      boost::optional<std::string> rVersionLabel_;                                // Label for the R version in use
      boost::optional<std::string> rVersionHome_;                                 // R home of the R version in use
      boost::optional<std::string> project_;                                      // Open project, if any
      boost::optional<core::FilePath> workingDirectory_;                          // Absolute path to the working directory of the session
      std::string activityState_;                                                 // TODO - Should be an enum with string conversions
      std::string displayLabel_;                                                  // Display label for the session
      core::json::Object launchParamsJson_;                                       // Parameters with which this session was launched
      bool isSavePromptRequired_;                                                 // Whether or not a save prompt is required
      boost::optional<bool> isExecuting_;                                         // Whether the session is currently executing code
      boost::optional<bool> isRunning_;                                           // Whether the session is currently running
      boost::optional<boost::posix_time::ptime> lastStateUpdatedTimestampUTC_;    // When the session was session state last updated
      boost::optional<bool> isInitial_;                                           // Whether or not this is the initial metadata for the session
      boost::optional<boost::posix_time::ptime> lastResumedTimestampUTC_;         // When the session was last resumed
      boost::optional<std::string> blockingSuspend_;                              // Things which are blocking the suspension of the session
      boost::optional<boost::posix_time::ptime> suspendTimestampUTC_;             // When the session was suspended
   };

protected:
   const std::string trueAsString_ = "1";  // constexpr when C++20
   const std::string falseAsString_ = "0"; // constexpr when C++20

   boost::shared_ptr<rstudio::core::database::IConnection> dbConnection_;

   /*
   * @brief Converts a string value read from the internal database to a bool
   * @details Unfortunatly, the internal database hasn't been consistant in how it stores boolean values as strings.
   *      For example, the "active_session_metadata" table defaults the "save_prompt_required" field to "not_required".
   * @return "1", "true", "True", "TRUE", "T", and "t" will return true.
   *         "0", "false", "False", "FALSE", "F" and "f", and any other string that is not empty which doesn't match the previous will return false.
   *         An empty string results in std::nullopt.
   */
   static std::optional<bool> stringToBool(std::string value);

   /*
   * @brief Gets the primary key for the licensed_user_table that matches userId and userName.
   * @param userId - POSIX user Id
   * @param userName - Username associated with the user
   * @param OUT licensedUserKey - The primary key for the licensed_user_table that matches userId and userName.
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard]] core::Error getKeyLicensedUsersTable(core::system::UidType userId, std::string_view userName, int * licensedUserKey);

public:
   DefaultInternalDBSessionPolicy(boost::shared_ptr<rstudio::core::database::IConnection> dbConnection);

   /*
   * @brief Records a new session launch in the internal database
   * @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
   * @param userId - POSIX user Id
   * @param userName - Username associated with the user
   * @param project - Open project for the session, if there is one. Otherwise, empty string, e.g. "my-project"
   * @param workingDir - Working directory for the session, e.g. "/home/user/my-project"
   * @param displayLabel - Display label for the session, e.g. "My R Session"
   * @param launchParamsJson - JSON formatted parameters that were sent to the Job Launcher for the session
   * @param OUT numAffectedRows - Number of rows inserted
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard]] core::Error recordSessionLaunch(std::string_view sessionId, core::system::UidType userId, std::string_view userName,
       std::string_view workbench, std::string_view project, const core::FilePath & workingDir, std::string_view displayLabel, const core::json::Object & launchParamsJson, 
       size_t * numAffectedRows = nullptr);

   /*
   * @brief Records a session state transition to pending in the internal database
   * @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
   * @param OUT numAffectedRows - Number of rows updated
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard]] core::Error recordSessionPending(std::string_view sessionId, size_t * numAffectedRows = nullptr);

   /*
   * @brief Records a session state transition to running in the internal database
   * @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
   * @param OUT numAffectedRows - Number of rows updated
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard]] core::Error recordSessionRunning(std::string_view sessionId, size_t * numAffectedRows = nullptr);

   /*
   * @brief Gets a session record from the active_session_metadata table
   * @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
   * @param OUT sessionRecord - Session record retrieved from the DB
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard]] core::Error getSessionRecord(std::string_view sessionId, SessionRecord * sessionRecord);

   /*
   * @brief Deletes a session record from the internal database
   * @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
   * @param OUT numAffectedRows - Number of rows deleted
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard]] core::Error deleteSessionRecord(std::string_view sessionId, size_t * numAffectedRows = nullptr);

   /*
   * @brief Gets the licensed user key for a given username
   * @param userName - Username to look up
   * @param OUT licensedUserKey - The primary key for the licensed_user_table that matches userName.
   * @return If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   core::Error getLicensedUserKeyForUsername(const std::string& userName, int& licensedUserKey);

   /*
   * @brief Gets all licensed user keys and their matching username in the licensed_users table
   * @param OUT userKeyToUsernameMap - Map of <key, username> pairs to fill from the table
   * @return If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   core::Error getAllLicensedUserKeys(std::unordered_map<int, std::string>& userKeyToUsernameMap);
};


/*
* @brief Implements a policy of reading and writing data for sessions that are no longer active to/from the audit database.
*/
class DefaultAuditDBSessionPolicy
{
public:

   /* 
   * @brief POD structure containing the columns that make up a row from the jobs table in the audit database
   */
   struct JobRecord
   {
      int jobKey_;                                                        // Auto-incrementing primary key
      std::string id_;                                                    // Unique job identifier from the job launcher
      boost::optional<std::string> cluster_;                              // Identifies the cluster
      boost::optional<std::string> jobName_;                              // Name of the job
      int licensed_user_key_;                                             // Key to the internal db's licensed_users table
      boost::optional<std::string> groupName_;                            // Group for the job
      boost::optional<core::json::Array> queues_;                         // Array of queue names as defined by the Job Launcher API
      boost::optional<core::FilePath> workingDirectory_;                  // Absolute path to the working directory of the job
      boost::optional<std::string> containerImage_;                       // Name of the container image the job is running on
      boost::optional<std::string> initContainerImage_;                   // TODO - What is it?
      boost::optional<std::string> host_;                                 // Host on which the job is running
      boost::optional<core::json::Array> placementConstraints_;           // Array of placement constraints as defined by the Job Launcher API
      boost::optional<core::json::Array> mounts_;                         // Array of mount configurations as defined by the Job Launcher API
      boost::optional<core::json::Array> config_;                         // Array of additional job configurations that only applies to the type of the requested cluster
      boost::optional<core::json::Array> resourceLimits_;                 // Array of resource limit configurations as defined by the Job Launcher API
      std::string status_;                                                // Current job status. Maps to Status struct in server/job_launcher/Job.hpp
      boost::optional<std::string> statusMessage_;                        // TODO - What is it?
      boost::optional<std::string> statusCode_;                           // TODO - What is it?
      int exitCode_;                                                      // Exit code of the job, if it has terminated
      boost::posix_time::ptime createdTimestampUTC_;                      // Time the session was created
      boost::optional<boost::posix_time::ptime> runningTimestampUTC_;     // Time the session changed to running state
      boost::posix_time::ptime terminatedTimestampUTC_ ;                  // Time the job changed to a terminated state
      boost::posix_time::ptime lastStateUpdatedTimestampUTC_;             // Time the job state last updated
      boost::optional<std::string> command_;                              // Command line command to run within the job
      boost::optional<std::string> executable_;                           // Executable to run within the job
      boost::optional<core::json::Array> args_;                           // Array of arguments passed to the command or executable as defined by the Job Launcher API
      boost::optional<std::string> stdin_;                                // Data that was written to the stdin stream of the job when its process launched
      boost::optional<core::json::Array> tags_;                           // Array of tags associated with the job. Each has its own meaning.
      boost::optional<core::json::Array> environment_;                    // Array of environment variables for the job as defined by the Job Launcher API
      boost::optional<boost::posix_time::ptime> submissionTimestampUTC_ ; // When the job was last submitted
      boost::optional<core::json::Object> metaData_;                      // Arbitrary JSON which can be stored with the job. Used by some plugins to provide additional functionality.
      boost::optional<std::string> resourceProfile_;                      // TODO - What is it?
      boost::optional<std::string> instanceId_;                           // TODO - What is it?
   };

   /*
   * @brief POD structure containing the columns that make up a row from the sessions table in the audit database
   */
   struct SessionRecord
   {
      int sessionKey_;                                                          // Auto-incrementing primary key
      std::string id_;                                                          // Session identifier. 8 characters
      int jobFK_;                                                               // FK to jobs table
      std::string workbench_;                                                   // TODO - Should be an enum with string conversions
      boost::posix_time::ptime lastUsedTimestampUTC_;                           // When the session was last used
      boost::optional<std::string> rVersion_;                                   // Version of R in use
      boost::optional<std::string> rVersionLabel_;                              // Label for the R version in use
      boost::optional<std::string> rVersionHome_;                               // R home of the R version in use
      boost::optional<std::string> project_;                                    // Open project, if any
      std::string displayLabel_;                                                // Display label for the session
      boost::optional<bool> isSavePromptRequired_;                              // Whether or not a save prompt is required
      boost::optional<bool> isExecuting_;                                       // Whether the session is currently executing code 
      boost::optional<bool> isRunning_;                                         // Whether the session is currently running
      boost::optional<bool> isInitial_;                                         // Whether or not this is the initial metadata for the session
      boost::optional<boost::posix_time::ptime> lastResumedTimestampUTC_;       // When the session was last resumed
      boost::optional<std::string> blockingSuspend_;                            // Things which are blocking the suspension of the session
      boost::optional<boost::posix_time::ptime> suspendTimestampUTC_;           // When the session was suspended
   };

protected:
   boost::shared_ptr<rstudio::core::database::IConnection> dbConnection_;

public:
   // Constant to indicate "all users" in queries
   static constexpr int ALL_USERS = -1;

   DefaultAuditDBSessionPolicy(boost::shared_ptr<rstudio::core::database::IConnection> dbConnection);

   /*
   * @brief Inserts a job record in the audit database if it does not exist
   * @details Be sure to call @getOrCreateUserRecord before this method to ensure the user record exists in the audit database
   * @param jobRecord - Job record to insert
   * @param OUT numAffectedRows - Number of rows inserted
   * @param OUT jobKey - The primary key of the job record that as generated by the database. Only valid if numAffectedRows == 1
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   core::Error createJobRecord(const JobRecord & jobRecord, size_t * numAffectedRows = nullptr, int * jobKey = nullptr);

   /*
   * @brief Inserts a session record in the audit database if it does not exist
   * @details Be sure to call @getOrCreateUserRecord and @createJobRecord before this method to ensure the user and job records
   *          exist in the audit database.
   * @param sessionRecord - Session record to insert
   * @param OUT numAffectedRows - Number of rows inserted
   * @param OUT sessionKey - The primary key of the session record that as generated by the database. Only valid if numAffectedRows == 1
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   core::Error createSessionRecord(const SessionRecord & sessionRecord, size_t * numAffectedRows = nullptr, int * sessionKey = nullptr);

   /*
   * @brief Retrieves all finished sessions from the audit database
   *
   * @param filterTimeBegin - The start time for filtering finished sessions.
   * @param filterTimeEnd - The end time for filtering finished sessions.
   * @param sessions - The array to populate with the retrieved session information.
   * 
   * @return core::Error - Success() on success; error otherwise.
   */
   core::Error getAllHistoricalSessions(const boost::posix_time::ptime & filterTimeBegin, 
                                        const boost::posix_time::ptime & filterTimeEnd,
                                        std::vector<std::pair<SessionRecord, JobRecord>> & records);

   /*
   * @brief Retrieves finished sessions from the audit database for a given user's licensed user foreign key ID.
   *
   * @param licensedUserFk - FK from the licensed_users table in the internal database.
   * @param filterTimeBegin - The start time for filtering finished sessions.
   * @param filterTimeEnd - The end time for filtering finished sessions.
   * @param sessions - The array to populate with the retrieved session information.
   * 
   * @return core::Error - Success() on success; error otherwise.
   */
   core::Error getHistoricalSessionsForUser(const int licensedUserFk, 
                                         const boost::posix_time::ptime & filterTimeBegin, 
                                         const boost::posix_time::ptime & filterTimeEnd,
                                         std::vector<std::pair<SessionRecord, JobRecord>> & records);
};


struct DefaultInternalDBToAuditDBSessionRecordTransform
{
   /*
   * @brief Transforms an internal database session record to audit database records
   * @details !Important! - This function will not set the primary key or foreign keys, as jobs and sessions use auto-incrementing
   *          primary keys, which can only be known at the time of insertion. Be sure to set these after calling this function.
   * @param internalDBSessionRecord - Session record from the internal database
   * @param jobId - Unique job identifier for the job
   * @param status - Current job status. Maps to strings in Status struct in server/job_launcher/Job.hpp
   * @param exitCode - Exit code for the job
   * @param terminatedTimestampUTC - When the job changed to a terminated state
   * @param OUT AuditDBSessionPolicy::auditDBJobRecord - Transformed job record ready for insertion to audit database
   * @param OUT AuditDBSessionPolicy::SessionRecord - Transformed session record ready for insertion to audit database
   */
   void operator() (const DefaultInternalDBSessionPolicy::SessionRecord& internalDBSessionRecord,
                    std::string_view jobId, std::string_view status, int exitCode, boost::posix_time::ptime terminatedTimestampUTC,
                    DefaultAuditDBSessionPolicy::JobRecord * auditDBJobRecord,
                    DefaultAuditDBSessionPolicy::SessionRecord * auditDBSessionRecord) const;
};


/*
* @brief Implements a policy of reading and writing session data to/from the "internal database" for active sessions and "audit database" for
* sessions that are no longer active.
* 
* @details This class makes use of Policy Based Design, which allows for decoupling of the strategy, depenendcies, implementation details for
* the actual storage operations and allows them to be swapped in future and in test.
* See: Andrei Alexandrescu, "Modern C++ Design", Addison-Wesley, 2001 if unfamiiliar.
* TODO - When we migrate to C++20 or later, we could use concepts to enforce the policies.
*
* This is unlike DBActiveSessionsStorage, which is centered around retreival of session data per user and a system that allows for file storage,
* db storage, and rpc storage.
*/
template <typename InternalDBSessionPolicy, typename AuditDBSessionPolicy, typename InternalDBToAuditDBSessionRecordTransform>
class DBSessionsStoragePolicy
{
protected:
   boost::shared_ptr<InternalDBSessionPolicy> internalDBSessionPolicy_;
   boost::shared_ptr<AuditDBSessionPolicy> auditDBSessionPolicy_;          // Can be nullptr, when the audit db is configured to be disabled
   InternalDBToAuditDBSessionRecordTransform dbSessionRecordTransform_;

public:

   /*
   * @brief Constructs a DBSessionsStoragePolicy with the given internal and audit database policies and a transform function
   * @param internalDBPolicy - Policy for reading and writing data to the internal database.
   * @param auditDBPolicy - Policy for reading and writing data to the audit database. Can be nullptr if the audit database is disabled.
   * @param dbSessionRecordTransform - Transform function that converts an internal database session record to audit db records
   */
   DBSessionsStoragePolicy(boost::shared_ptr<InternalDBSessionPolicy> internalDBPolicy,
                           boost::shared_ptr<AuditDBSessionPolicy> auditDBPolicy,
                           InternalDBToAuditDBSessionRecordTransform && dbSessionRecordTransform)
      : internalDBSessionPolicy_(internalDBPolicy),
        auditDBSessionPolicy_(auditDBPolicy),
        dbSessionRecordTransform_(std::move(dbSessionRecordTransform))
   {}

   // Delete copy constructor and copy assignment to prevent accidental copying
   DBSessionsStoragePolicy(const DBSessionsStoragePolicy&) = delete;
   DBSessionsStoragePolicy& operator=(const DBSessionsStoragePolicy&) = delete;

   // Default move constructor and move assignment
   DBSessionsStoragePolicy(DBSessionsStoragePolicy&&) = default;
   DBSessionsStoragePolicy& operator=(DBSessionsStoragePolicy&&) = default;

   /*
   * @brief Records a new session launch
   * @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
   * @param userId - POSIX user Id
   * @param userName - Username associated with the user
   * @param project - Open project for the session, if there is one. Otherwise, empty string, e.g. "my-project"
   * @param workingDir - Working directory for the session, e.g. "/home/user/my-project"
   * @param displayLabel - Display label for the session, e.g. "My R Session"
   * @param launchParamsJson - JSON formatted parameters that were sent to the Job Launcher for the session
   * @param OUT numAffectedRows - Number of rows inserted
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard]] core::Error recordSessionLaunch(std::string_view sessionId, core::system::UidType userId, std::string_view userName,
       std::string_view workbench, std::string_view project, const core::FilePath & workingDir, std::string_view displayLabel, 
       const core::json::Object & launchParamsJson, size_t * numAffectedRows = nullptr)
   {
      if( internalDBSessionPolicy_ == nullptr )
      {
         return core::Error(boost::system::errc::not_connected, "Cannot record launch of session " + std::string(sessionId) + ". Internal Database Policy is nullptr", ERROR_LOCATION);
      }

      return internalDBSessionPolicy_->recordSessionLaunch(sessionId, userId, userName, workbench, project, workingDir, displayLabel, launchParamsJson, numAffectedRows);
   }

   /*
   * @brief Records a session state transition to pending in the internal database
   * @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
   * @param OUT numAffectedRows - Number of rows updated
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard, maybe_unused]] core::Error recordSessionPending(std::string_view sessionId, size_t * numAffectedRows = nullptr)
   {
      if( internalDBSessionPolicy_ == nullptr )
      {
         return core::Error(boost::system::errc::not_connected, "Cannot record session state change to pending for session: " + std::string(sessionId) + ". Internal Database Policy is nullptr", ERROR_LOCATION);
      }

      return internalDBSessionPolicy_->recordSessionPending(sessionId, numAffectedRows);
   }

   /*
   * @brief Records a session state transition to running in the internal database
   * @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
   * @param OUT numAffectedRows - Number of rows updated
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard, maybe_unused]] core::Error recordSessionRunning(std::string_view sessionId, size_t * numAffectedRows = nullptr)
   {
      if( internalDBSessionPolicy_ == nullptr )
      {
         return core::Error(boost::system::errc::not_connected, "Cannot record session state change to running for session: " + std::string(sessionId) + ". Internal Database Policy is nullptr", ERROR_LOCATION);
      }

      return internalDBSessionPolicy_->recordSessionRunning(sessionId, numAffectedRows);
   }

   /*
   * @brief Records a session state transition to terminated by copying the data from the internal database to the audit db and updating the state
   * @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
   * @param jobId - Uniquely identifies the job. This id should come from the Job Launcher.
   * @param status - Status of the job, e.g. "finished", "killed", "canceled", etc.
   * @param exitCode - Code the session process exited with, if an exit code was available
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard]] core::Error recordSessionTerminated(std::string_view sessionId, std::string_view jobId, std::string_view status, int exitCode)
   {
      if( internalDBSessionPolicy_ == nullptr )
      {
         return core::Error(boost::system::errc::not_connected, "Cannot record termination of session: " + std::string(sessionId) + ". Internal Database Policy is nullptr", ERROR_LOCATION);
      }

      if ( !isTerminalJobStatus(status) )
      {
         return core::Error(boost::system::errc::invalid_argument, "Cannot record termination of session " + std::string(sessionId) + ". Non-terminal status of " + 
            std::string(status) + " was given.", ERROR_LOCATION);
      }

      if (server_core::database::audit::isEnabled())
      {
         if( auditDBSessionPolicy_ == nullptr )
         {
            return core::Error(boost::system::errc::not_connected, "Cannot record termination of session " + std::string(sessionId) + ". Audit Database Policy is nullptr", ERROR_LOCATION);
         }

         // Sqlite does not support "WITH" or "RETURNING", otherwise we could have done this all in one statement

         // Get the session record from the internal database
         typename InternalDBSessionPolicy::SessionRecord sessionRecord;
         core::Error error = internalDBSessionPolicy_->getSessionRecord(sessionId, &sessionRecord);
         if (error)
            return error;

         // Transform the record to params the audit database policy will accept
         typename AuditDBSessionPolicy::JobRecord auditDBJobRecord;
         typename AuditDBSessionPolicy::SessionRecord auditDBSessionRecord;
         boost::posix_time::ptime terminatedTimestampUTC = boost::posix_time::second_clock::universal_time();

         dbSessionRecordTransform_(sessionRecord, jobId, status, exitCode, terminatedTimestampUTC, &auditDBJobRecord, &auditDBSessionRecord);

         // NOTE - SQLITE does not support chaining insert using keyword `WITH`, so we have to do this in multiple steps
         //        If any of them fail, we might have a record in one table but not the others.
         //        Can't really do it in a transaction either, because the session is still in internal db format and it needs the keys
         //        to be changed into audit db format before insertion.
         // Also be aware that other nodes may have updated one table and we may update another. The data should be the same either way
         // as long as there is only one source and that souce has the same data which it is making the calls with

         // Record the job in the audit database
         size_t numRowsAffected = 0;
         int jobKey = -1;
         error = auditDBSessionPolicy_->createJobRecord(auditDBJobRecord, &numRowsAffected, &jobKey);
         if (error)
            return error;

         auditDBJobRecord.jobKey_ = jobKey;
         auditDBSessionRecord.jobFK_ = jobKey;

         // Record the session record in the audit database
         int sessionKey = -1;
         error = auditDBSessionPolicy_->createSessionRecord(auditDBSessionRecord, &numRowsAffected, &sessionKey);
         if (error)
            return error;
         
         auditDBSessionRecord.sessionKey_ = sessionKey;
      }

      // Delete the record in the internal database
      core::Error error = internalDBSessionPolicy_->deleteSessionRecord(sessionId);
      if (error)
         return error;

      return core::Success();
   }
};

/*
* @brief Creates a new DBSessionsStoragePolicy
* @details Contains the commonly used boiler plate to create the policy and all of its injected dependencies assuming those
*          dependencies are the types in this file. If you wish to inject dependencies of differing types, do not use this
*          function and instead construct the policy manually.
*/
core::Result<std::unique_ptr<DBSessionsStoragePolicy<DefaultInternalDBSessionPolicy,
                                                     DefaultAuditDBSessionPolicy,
                                                     DefaultInternalDBToAuditDBSessionRecordTransform>>>
CreateDBSessionPolicy();


} // namespace storage
} // namespace server
} // namespace rstudio

#endif