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

#include <boost/date_time/posix_time/posix_time.hpp>
#include <boost/shared_ptr.hpp>

#include <core/Database.hpp>
#include <core/Result.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/system/User.hpp>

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

namespace storage {

struct ActiveSessionRecord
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
   int suspendSize_;                                                           // How any bytes the suspended session takes up on the file system
};

struct ProjectMetadata
{
   std::string projectId;
   std::string name;
   int ownerId, userId;        // licensed_users id for the owner of the project and current user accessing it
   std::string canonicalPath;
   std::string displayPath;
   core::json::Array projectPaths;
   std::string displayName;
   core::json::Array editors;
   std::string lastRVersion;
   std::string lastPythonVersion;
   core::json::Object launchParams;
   boost::posix_time::ptime created;
   boost::posix_time::ptime shareTime;
   std::string lastSessionId;
   boost::posix_time::ptime lastUsed;
   std::string lastEditor;
   bool isClosed;
   boost::optional<core::json::Array> sharedUsers;
};

// Same struct as ProjectMetadata but with all fields optional, for use in project updates where only some fields may be updated
struct ProjectMetadataUpdate
{
   core::Result<boost::optional<core::database::Query>> translateToUpdateProjectMetadataQuery(boost::shared_ptr<core::database::IConnection> dbConnection, int licensedUserId) const;
   core::Result<boost::optional<core::database::Query>> translateToInsertProjectMetadataQuery(boost::shared_ptr<core::database::IConnection> dbConnection, int licensedUserId) const;
   core::Result<boost::optional<core::database::Query>> translateToUpsertUserProjectQuery(boost::shared_ptr<core::database::IConnection> dbConnection, int licensedUserId) const;

   ProjectMetadataUpdate() = default;
   ProjectMetadataUpdate(const ProjectMetadataUpdate&) = default;
   ProjectMetadataUpdate(ProjectMetadataUpdate&&) = default;
   ProjectMetadataUpdate(const ProjectMetadata& other);

   ProjectMetadataUpdate& operator=(const ProjectMetadataUpdate&) = default;
   ProjectMetadataUpdate& operator=(ProjectMetadataUpdate&&) = default;

   std::string projectId;
   boost::optional<std::string> name;
   boost::optional<int> ownerId;
   boost::optional<int> userId;
   boost::optional<std::string> canonicalPath;
   boost::optional<std::string> displayPath;
   boost::optional<core::json::Array> projectPaths;
   boost::optional<std::string> displayName;
   boost::optional<core::json::Array> editors;
   boost::optional<std::string> lastRVersion;
   boost::optional<std::string> lastPythonVersion;
   boost::optional<core::json::Object> launchParams;
   boost::optional<boost::posix_time::ptime> shareTime;
   boost::optional<std::string> lastSessionId;
   boost::optional<boost::posix_time::ptime> lastUsed;
   boost::optional<std::string> lastEditor;
   boost::optional<bool> isClosed;
   boost::optional<core::json::Array> sharedUsers;
};

/*
* @brief Records a new session launch in the internal database
* @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
* @param userId - POSIX user Id
* @param username - Username associated with the user
* @param workbench - The workbench (aka editor, IDE) for the session
* @param project - Open project for the session, if there is one. Otherwise, empty string, e.g. "my-project"
* @param workingDir - Working directory for the session, e.g. "/home/user/my-project"
* @param displayLabel - Display label for the session, e.g. "My R Session"
* @param launchParamsJson - JSON formatted parameters that were sent to the Job Launcher for the session
* @param OUT numAffectedRows - Number of rows inserted
* @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
*/
core::Error recordSessionLaunch(const std::string& sessionId,
                                core::system::UidType userId,
                                const std::string& username,
                                const std::string& workbench,
                                const std::string& project,
                                const core::FilePath & workingDir,
                                const std::string& displayLabel,
                                const core::json::Object & launchParamsJson,
                                size_t * numAffectedRows = nullptr);

/*
* @brief Records a session state transition to pending in the internal database
* @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
* @param newState - The desired new activity state.
* @param prevStates - List of previous states to transition from. When the current state does not match one of these previous states, the
* record is not updated and numAffectedRows = 0 is returned. This usually means another workbench node processed the job's state change, or it was not
* in the expected state for some other reason. Either way, this allows each node to atomically update the row and then - if that node performed the update,
* allows only one node to do further action, like recording the session in the audit database.
* @param OUT numAffectedRows - Number of rows updated. 0 if the current state does not match one of the previous states.
* @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
*/
core::Error recordSessionStateChange(const std::string& sessionId,
                                     const std::string& username,
                                     const std::string& newState,
                                     const std::vector<std::string>& prevStates,
                                     size_t * numAffectedRows = nullptr);

/*
* @brief Records a state change for a terminated session.
* @param sessionId - the session id
* @param username - the user
* @param jobId - the job id for the terminated job
* @param status - the terminated job's status
* @param exitcode - the terminated job's exit code
* @param noExitCode - true if the job has no exit code (terminated by a shutdown)
* @param OUT pSessionTerminated - True if the session's state was updated - so we are the node that finished the session
* @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
*/
core::Error recordSessionTerminated(const std::string& sessionId,
                                    const std::string& username,
                                    const std::string& jobId,
                                    const std::string& status,
                                    int exitCode,
                                    bool noExitCode,
                                    bool* pSessionTerminated);

/*
 * @brief Copies the active_session_metadata record to the audit db and creates a record for the job
 */
core::Error recordSessionToAuditDB(const std::string& sessionId, const std::string& username, const std::string& jobId, const std::string& status, int exitCode);

/*
* @brief Gets a session record from the active_session_metadata table
* @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
* @param OUT sessionRecord - Session record retrieved from the DB
* @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
*/
core::Error getActiveSessionRecord(const std::string& sessionId, ActiveSessionRecord* sessionRecord);

/*
* @brief Deletes a session record from the internal database
* @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
* @param OUT numAffectedRows - Number of rows deleted
* @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
*/
core::Error deleteActiveSessionRecord(const std::string& sessionId, size_t* numAffectedRows = nullptr);

/*
* @brief Gets the licensed user key for a given username
* @param username - Username to look up
* @param OUT licensedUserKey - The primary key for the licensed_user_table that matches username.
* @return If the operation was successful, returns core::Success(). Otherwise, returns an error.
*/
core::Error getLicensedUserKeyForUsername(const std::string& username, int& licensedUserKey);

/*
* @brief Gets all licensed user keys and their matching username in the licensed_users table
* @param OUT userKeyToUsernameMap - Map of <key, username> pairs to fill from the table
* @return If the operation was successful, returns core::Success(). Otherwise, returns an error.
*/
core::Error getAllLicensedUserKeys(std::unordered_map<int, std::string>& userKeyToUsernameMap);



//-------------- Audit DB ---------------------

/*
* @brief POD structure containing the columns that make up a row from the jobs table in the audit database
*/
struct AuditJobRecord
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
struct AuditSessionRecord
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

// Constant to indicate "all users" in queries
static constexpr int ALL_USERS = -1;

/*
* @brief Inserts a job record in the audit database if it does not exist
* @details Be sure to call @getOrCreateUserRecord before this method to ensure the user record exists in the audit database
* @param jobRecord - Job record to insert
* @param OUT numAffectedRows - Number of rows inserted
* @param OUT jobKey - The primary key of the job record that as generated by the database. Only valid if numAffectedRows == 1
* @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
*/
core::Error createAuditJobRecord(const AuditJobRecord& jobRecord, size_t* numAffectedRows = nullptr, int* jobKey = nullptr);

/*
* @brief Inserts a session record in the audit database if it does not exist
* @details Be sure to call @getOrCreateUserRecord and @createJobRecord before this method to ensure the user and job records
*          exist in the audit database.
* @param sessionRecord - Session record to insert
* @param OUT numAffectedRows - Number of rows inserted
* @param OUT sessionKey - The primary key of the session record that as generated by the database. Only valid if numAffectedRows == 1
* @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
*/
core::Error createAuditSessionRecord(const AuditSessionRecord& sessionRecord, size_t* numAffectedRows = nullptr, int* sessionKey = nullptr);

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
                                     std::vector<std::pair<AuditSessionRecord, AuditJobRecord>> & records);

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
                                      std::vector<std::pair<AuditSessionRecord, AuditJobRecord>> & records);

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
void transformActiveSessionToAuditDB(const ActiveSessionRecord& internalDBSessionRecord,
                 const std::string& jobId, const std::string& status, int exitCode, boost::posix_time::ptime terminatedTimestampUTC,
                 AuditJobRecord* auditDBJobRecord, AuditSessionRecord* auditDBSessionRecord);

/*
* @brief Sets the session's activity state by updating the database.
* @param sessionId - The session id
* @param username - The session's owner.
* @param newState - The desired new session activity state.
* @param prevStates - The list of previous states to transition from.
* @param OUT pNumAffectedRows - Returns 0 if the update did not find a session or the prevState values did not match. This usually means another node
* updated the ession state.
*/
core::Error setSessionActivityState(const std::string& sessionId,
                                    const std::string& username,
                                    const std::string& newState,
                                    const std::vector<std::string>& prevStates,
                                    size_t *pNumAffectedRows);

/* @brief Sets the session's activity state by updating the database.
* @param sessionId - The session id
* @param username - The session's owner.
* Returns the current activity state for the given sessionId and owner.
*/
std::string getSessionActivityState(const std::string& sessionId, const std::string& username);

core::Error getActiveSessionRecords(const std::string& username, std::vector<ActiveSessionRecord> *pResults);

core::Error insertActiveSessionRecord(const ActiveSessionRecord& record, const std::string& username, size_t* numAffectedRows = nullptr);

core::Error updateActiveSessionRecord(const ActiveSessionRecord& record, const std::string& username, size_t* numAffectedRows = nullptr);

enum class ProjectAccess
{
   NoAccess,
   Owner,
   Shared,
   NewProject,
};

core::Result<ProjectAccess> getProjectAccessLevel(const std::string& projectId,
                                                  const std::string& username);

core::Error getProjectMetadata(const std::string& username, std::vector<ProjectMetadata> *pResults);

core::Error getProjectMetadataById(const std::string& projectId, ProjectMetadata* pResult);

core::Error upsertProjectMetadata(ProjectMetadataUpdate project, const std::string& username);

core::Error updateProjectClosedState(const std::string& username, const std::string& projectId, bool isClosed);

core::Error recordSessionResuming(const std::string& username, const std::string& sessionId, const std::string& launchParams);

void recordSessionSuspending(const std::string& sessionId, const std::string& username);

std::string getProjectPath(const std::string& projectId,
                           boost::shared_ptr<core::database::IConnection> connection = nullptr);

std::string getProjectIdForPath(const std::string& projectPath, const core::system::User& user,
                                boost::shared_ptr<core::database::IConnection> connection = nullptr);

std::string allocateSessionId();

core::Result<std::string> allocateProjectId(const std::string& proposedProjectId = "");


} // namespace storage
} // namespace server
} // namespace rstudio

#endif
