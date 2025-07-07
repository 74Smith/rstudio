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

#include <shared_core/SafeConvert.hpp>

#include <server/DBSessionStoragePolicy.hpp>

#include <algorithm>


namespace rstudio {
namespace server {
namespace storage {


InternalDBSessionPolicy::InternalDBSessionPolicy(boost::shared_ptr<rstudio::core::database::IConnection> dbConnection)
   : dbConnection_(dbConnection)
{};

std::optional<bool> InternalDBSessionPolicy::stringToBool(std::string value)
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

core::Error InternalDBSessionPolicy::getKeyLicensedUsersTable(core::system::UidType userId, std::string_view userName, int * licensedUserKey)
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

core::Error InternalDBSessionPolicy::recordSessionLaunch(std::string_view sessionId, core::system::UidType userId, std::string_view userName,
   std::string_view project, const core::FilePath & workingDir, std::string_view displayLabel, const core::json::Object & launchParamsJson,
   size_t * numAffectedRows)
{
   if (numAffectedRows)
      *numAffectedRows = 0;

   // The SOCI library we are currently using will not accept std::string_view, const char *, or char *. It only accepts std::string for text 
   // fields. Not only that, but the string has to have a lifetime that outlasts, both the query and the execution, so making temporary 
   // strings in our wrapper of the library won't work either. Therefore, we will convert here and hope SOCI updates in the future, such that
   // this will be the only location needing edits when they do.
   const std::string sessionIdAsString(sessionId);
   const std::string usernameAsString(userName);
   const std::string workbench(kWorkbenchRStudio);
   const std::string projectAsString(project);
   const std::string activityStateAsString(core::r_util::kActivityStateLaunching);
   const std::string displayLabelAsString(displayLabel);

   // These are params that need to be transformed
   std::string workingDirAsString = workingDir.getAbsolutePath();
   std::replace(workingDirAsString.begin(), workingDirAsString.end(), '\\', '/');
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

   // We much get the Foreign Key for the user from licensed_users
   int licensedUserFK = -1;
   core::Error error = getKeyLicensedUsersTable(userId, usernameAsString, &licensedUserFK);
   if (error)
      return error;

   core::database::Query query = dbConnection_->query("INSERT INTO active_session_metadata(session_id, user_id, workbench, created, last_used, project, working_directory, activity_state, label, launch_parameters, save_prompt_required, executing, running, last_state_updated, initial) "
      "VALUES (:session_id, :user_id, :workbench, :created, :last_used, :project, :working_directory, :activity_state, :label, :launch_parameters, :save_prompt_required, :executing, :running, :last_state_updated, :initial)")
      .withInput(sessionIdAsString, "session_id")
      .withInput(licensedUserFK, "user_id")
      .withInput(usernameAsString, "user_name")
      .withInput(workbench, "workbench")
      .withInput(createdTime, "created")
      .withInput(lastUsedTime, "last_used")
      .withInput(projectAsString, "project")
      .withInput(workingDirAsString, "working_directory")
      .withInput(activityStateAsString, "activity_state")
      .withInput(displayLabelAsString, "label")
      .withInput(launchParamsAsString, "launch_parameters")
      .withInput(falseAsString_, "save_prompt_required")
      .withInput(falseAsString_, "executing")
      .withInput(falseAsString_, "running")
      .withInput(lastStateUpdatedTime, "last_state_updated")
      .withInput(trueAsString_, "initial");

   // TODO - Currently, rworskspaces also writes session data to the same table. When a row with the same PK is there, SOCI will throw
   //    an exception with constraint_violation. Our wrapper does not simply report zero rows affected, instead we get the error here. 
   //    See Ticket #8468
   error = dbConnection_->execute(query);
   if (error)
      return error;

   if (numAffectedRows)
      *numAffectedRows = query.getAffectedRows();

   return core::Success();
}


} // namespace storage
} // namespace server
} // namespace rstudio