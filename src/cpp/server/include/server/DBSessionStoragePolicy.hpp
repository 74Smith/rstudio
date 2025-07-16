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

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>


namespace rstudio {
namespace server {
namespace storage {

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
template <typename InternalDBSessionPolicy, typename AuditDBSessionPolicy>
class DBSessionsStoragePolicy
{
protected:
   InternalDBSessionPolicy & internalDBSessionPolicy_;
   AuditDBSessionPolicy & auditDBSessionPolicy_;

public:

   DBSessionsStoragePolicy(InternalDBSessionPolicy & internalDBPolicy, AuditDBSessionPolicy & auditDBPolicy)
      : internalDBSessionPolicy_(internalDBPolicy),
        auditDBSessionPolicy_(auditDBPolicy)
   {}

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
       std::string_view project, const core::FilePath & workingDir, std::string_view displayLabel, const core::json::Object & launchParamsJson,
      size_t * numAffectedRows = nullptr)
   {
      return internalDBSessionPolicy_.recordSessionLaunch(sessionId, userId, userName, project, workingDir, displayLabel, launchParamsJson, numAffectedRows);
   }

   /*
   * @brief Records a session state transition to pending in the internal database
   * @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
   * @param OUT numAffectedRows - Number of rows updated
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard, maybe_unused]] core::Error recordSessionPending(std::string_view sessionId, size_t * numAffectedRows = nullptr)
   {
      return internalDBSessionPolicy_.recordSessionPending(sessionId, numAffectedRows);
   }

   /*
   * @brief Records a session state transition to running in the internal database
   * @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
   * @param OUT numAffectedRows - Number of rows updated
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard, maybe_unused]] core::Error recordSessionRunning(std::string_view sessionId, size_t * numAffectedRows = nullptr)
   {
      return internalDBSessionPolicy_.recordSessionRunning(sessionId, numAffectedRows);
   }
};

/*
* @brief Implements a policy of reading and writing data for active sessions to/from the internal database.
*/
class InternalDBSessionPolicy
{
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
   [[maybe_unused]] static std::optional<bool> stringToBool(std::string value);

   /*
   * @brief Gets the primary key for the licensed_user_table that matches userId and userName.
   * @param userId - POSIX user Id
   * @param userName - Username associated with the user
   * @param OUT licensedUserKey - The primary key for the licensed_user_table that matches userId and userName.
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard]] core::Error getKeyLicensedUsersTable(core::system::UidType userId, std::string_view userName, int * licensedUserKey);

public:
   InternalDBSessionPolicy(boost::shared_ptr<rstudio::core::database::IConnection> dbConnection);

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
       std::string_view project, const core::FilePath & workingDir, std::string_view displayLabel, const core::json::Object & launchParamsJson, 
       size_t * numAffectedRows = nullptr);

   /*
   * @brief Records a session state transition to pending in the internal database
   * @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
   * @param OUT numAffectedRows - Number of rows updated
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard, maybe_unused]] core::Error recordSessionPending(std::string_view sessionId, size_t * numAffectedRows = nullptr);

   /*
   * @brief Records a session state transition to running in the internal database
   * @param sessionId - Uniquely identifies the session. Eight hexadecimal chars, not the long session id that is a concatenation of multiple ids
   * @param OUT numAffectedRows - Number of rows updated
   * @return core::Error - If the operation was successful, returns core::Success(). Otherwise, returns an error.
   */
   [[nodiscard, maybe_unused]] core::Error recordSessionRunning(std::string_view sessionId, size_t * numAffectedRows = nullptr);
};

/*
* @brief Implements a policy of reading and writing data for sessions that are no longer active to/from the audit database.
* @details TODO - The implementation of this policy is a placeholder for when the audit database interfaces are defined.
*/
class AuditDBSessionPolicy
{
public:

};


} // namespace storage
} // namespace server
} // namespace rstudio

#endif