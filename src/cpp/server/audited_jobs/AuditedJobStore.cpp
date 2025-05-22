/*
 * AuditedJobStore.cpp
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

#include "AuditedJobStore.hpp"
#include "AuditedJob.hpp"

#include <core/Database.hpp>
#include <core/DateTime.hpp>
#include <shared_core/json/Json.hpp>
#include <core/RegexUtils.hpp>
#include <server_core/ServerDatabase.hpp>
#include <server_core/ServerDatabase.hpp>

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace audited_jobs {

const std::string AUDITED_JOB_COL_ID = "id";
const std::string AUDITED_JOB_COL_STATUS = "status";
const std::string AUDITED_JOB_COL_USER_ID = "user_id";
const std::string AUDITED_JOB_COL_LAUNCHER_JOB_ID = "launcher_job_id";
const std::string AUDITED_JOB_COL_LAUNCHER_DATA = "launcher_data";
const std::string AUDITED_JOB_COL_STORAGE_URI = "storage_uri";
const std::string AUDITED_JOB_COL_CREATED = "created";


const std::string BASE_SELECT = "SELECT id, status, user_id, launcher_job_id, launcher_data, storage_uri, created FROM audited_jobs ";

// regex to match a localhost file uri
const boost::regex uriMatcher(R"(^file:\/\/\/[a-zA-Z0-9._\/-]+$)");

core::Result<AuditedJob> rowToJob(const Row& row)
{
   std::string id = row.get<std::string>(AUDITED_JOB_COL_ID);
   std::string statusStr = row.get<std::string>(AUDITED_JOB_COL_STATUS);
   int userId = row.get<int>(AUDITED_JOB_COL_USER_ID);
   std::string launcherJobId = row.get<std::string>(AUDITED_JOB_COL_LAUNCHER_JOB_ID);
   
   boost::optional <std::string> launcherData;
   soci::indicator launcherDataInd = row.get_indicator(AUDITED_JOB_COL_LAUNCHER_DATA);
   if (launcherDataInd != soci::i_null)
   {
      launcherData = row.get<std::string>(AUDITED_JOB_COL_LAUNCHER_DATA);
   } else {
      launcherData = boost::none;
   }

   boost::optional <std::string> storageUri;
   soci::indicator storageUriInd = row.get_indicator(AUDITED_JOB_COL_STORAGE_URI);
   if (storageUriInd != soci::i_null)
   {
      storageUri = row.get<std::string>(AUDITED_JOB_COL_STORAGE_URI);
   } else {
      storageUri = boost::none;
   }

   boost::posix_time::ptime created;
   std::string createdString = row.get<std::string>(AUDITED_JOB_COL_CREATED);
   if (!date_time::parseUtcTimeFromIso8601String(createdString, &created))
   { 
      return Unexpected(systemError(boost::system::errc::invalid_argument, "Invalid created time: " + createdString, ERROR_LOCATION));
   }
   
   auto status = stringToStatus(statusStr);
   if (!status)
   {
      return Unexpected(systemError(boost::system::errc::invalid_argument,
                     "Invalid AuditedJobStatus string: " + statusStr,
                     ERROR_LOCATION));
   }

   return AuditedJob{id, status.value(), userId, launcherJobId, launcherData, storageUri, created};
}

AuditedJobStore::AuditedJobStore(DatabaseConnectionFactory getConnection)
    : getConnection_(std::move(getConnection)) {};

core::Result<boost::optional<AuditedJob>> AuditedJobStore::getJobById(const std::string& id, const std::string withOwnerUsername)
{
   std::string key;
   std::string statusStr;
   std::string launcherJobId;   
   int userId;
   std::string createdString;
   boost::optional<std::string> launcherDataStr;
   boost::optional<std::string> storageUri;

   const auto connection = getConnection_();
   if (!connection)
   {
      return Unexpected(
         systemError(boost::system::errc::resource_unavailable_try_again,
                     "Failed to get database connection",
                     ERROR_LOCATION));
   }


   std::string selectSQL = BASE_SELECT + " WHERE id = :id";
   if (!withOwnerUsername.empty())
   {
      selectSQL = selectSQL + " AND user_id = (SELECT id FROM licensed_users "
                              "WHERE user_name = :withOwnerUsername OR "
                              "posix_name = :withOwnerUsername)";
   }

   Query query = connection->query(selectSQL)
      .withOutput(key)
      .withOutput(statusStr)
      .withOutput(userId)
      .withOutput(launcherJobId)
      .withOutput(launcherDataStr)
      .withOutput(storageUri)
      .withOutput(createdString)
      .withInput(id, "id");


   if (!withOwnerUsername.empty()) 
   {
      query = query.withInput(withOwnerUsername, "withOwnerUsername");
   }

   Error error = connection->execute(query);
   if (error)
   {
      return Unexpected(error);
   }

   if (key.empty())
   {
      return boost::none;
   }

   auto status = stringToStatus(statusStr);
   if (!status)
   {
      return Unexpected(systemError(boost::system::errc::invalid_argument,
         "Invalid AuditedJobStatus string: " + statusStr,
         ERROR_LOCATION));
   }

   boost::posix_time::ptime created;
   if (!date_time::parseUtcTimeFromIso8601String(createdString, &created))
   { 
      return Unexpected(systemError(boost::system::errc::invalid_argument, "Invalid created time: " + createdString, ERROR_LOCATION));
   }

   boost::optional<AuditedJob> job = AuditedJob{key, status.value(), userId, launcherJobId, launcherDataStr, storageUri, created};
   return job;
}

core::Result<boost::optional<AuditedJob>> AuditedJobStore::getJobByLauncherJobId(const std::string& launcherJobId)
{
   std::string key;
   std::string statusStr;
   std::string outputLauncherJobId;   
   int userId;
   std::string createdString;
   boost::optional<std::string> launcherDataStr;
   boost::optional<std::string> storageUri;

   const auto connection = getConnection_();
   if (!connection)
   {
      return Unexpected(
         systemError(boost::system::errc::resource_unavailable_try_again,
                     "Failed to get database connection",
                     ERROR_LOCATION));
   }


   std::string selectSQL = BASE_SELECT + " WHERE launcher_job_id = :launcherJobId";
   Query query = connection->query(selectSQL)
      .withOutput(key)
      .withOutput(statusStr)
      .withOutput(userId)
      .withOutput(outputLauncherJobId)
      .withOutput(launcherDataStr)
      .withOutput(storageUri)
      .withOutput(createdString)
      .withInput(launcherJobId);

   Error error = connection->execute(query);
   if (error)
   {
      return Unexpected(error);
   }

   if (key.empty())
   {
      return boost::none;
   }

   auto status = stringToStatus(statusStr);
   if (!status)
   {
      return Unexpected(systemError(boost::system::errc::invalid_argument,
         "Invalid AuditedJobStatus string: " + statusStr,
         ERROR_LOCATION));
   }

   boost::posix_time::ptime created;
   if (!date_time::parseUtcTimeFromIso8601String(createdString, &created))
   { 
      return Unexpected(systemError(boost::system::errc::invalid_argument, "Invalid created time: " + createdString, ERROR_LOCATION));
   }

   boost::optional<AuditedJob> job = AuditedJob{key, status.value(), userId, outputLauncherJobId, launcherDataStr, storageUri, created};
   return job;
}

core::Result<AuditedJob> AuditedJobStore::createJob(const std::string& auditedJobId, const std::string& launcherJobId, const std::string& userName, const std::string& storageUri)
{
   const auto connection = getConnection_();
   if (!connection) 
   {
      return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
         "Failed to get database connection",
         ERROR_LOCATION));
   }

   core::Result <std::string> pendingStatus = statusToString(AuditedJobStatus::PENDING);
   if (!pendingStatus)
   {
      return Unexpected(pendingStatus.error());
   }

   if (!regex_utils::match(storageUri, uriMatcher))
   {
      return Unexpected(systemError(boost::system::errc::invalid_argument, "Invalid storage uri: " + storageUri, ERROR_LOCATION));
   }

   // query the database to get back the user id for the username supplied
   int userId = -1;
   std::string selectSQL = "SELECT id FROM licensed_users WHERE user_name = :username OR posix_name = :username";
   database::Query query = connection->query(selectSQL)
      .withInput(userName, "username")
      .withOutput<int>(userId);

   Error error = connection->execute(query);
   if (error)
   {
      return Unexpected(error);
   }
   if (userId == -1)
      return Unexpected(Error(boost::system::errc::invalid_argument,
                              "User " + userName + " does not exist",
                              ERROR_LOCATION));

   query = connection->query(
       "INSERT INTO audited_jobs (id, launcher_job_id, user_id, status, storage_uri) "
       "VALUES (:id, :launcherJobId, :userId, :status, :storageUri);")
        .withInput(auditedJobId)
        .withInput(launcherJobId)
        .withInput(userId)
        .withInput(pendingStatus.value())
        .withInput(storageUri);

   error = connection->execute(query);
   if (error)
   {
      return Unexpected(error);
   }

   // get the job back - some values are set at the database level so we get their new values back for simplicity
   core::Result<boost::optional<AuditedJob>> jobResultBack = getJobById(auditedJobId);
   if (!jobResultBack)
   {
      return Unexpected(jobResultBack.error());
   }
   else if (!jobResultBack.value())
   {
      // this case is inplausible - if we just created the job it should be there
      return Unexpected(systemError(boost::system::errc::invalid_argument, "Job not found: " + auditedJobId, ERROR_LOCATION));
   } 
   else
   {
      LOG_DEBUG_MESSAGE("Added job to audit store: " + auditedJobId);
      return jobResultBack.value().value();
   }
}

core::Result<AuditedJob> AuditedJobStore::completeJob(std::string id)
{
   core::Result<boost::optional<AuditedJob>> jobResult = getJobById(id);
   if (!jobResult)
   {
      return Unexpected(systemError(boost::system::errc::invalid_argument, "Error getting job: " + id, ERROR_LOCATION));
   }

   boost::optional<AuditedJob> maybeJob = jobResult.value();
   if (!maybeJob)
   {
      return Unexpected(systemError(boost::system::errc::invalid_argument, "Job not found: " + id, ERROR_LOCATION));
   }

   const auto connection = getConnection_();
   if (!connection)
   {
      return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
         "Failed to get database connection",
         ERROR_LOCATION));
   }

   std::string completedString = statusToString(AuditedJobStatus::COMPLETED);
   const char* updateSQL = R"(
         UPDATE audited_jobs
         SET status = :status
         WHERE id = :id;
      )";

   database::Query query = connection->query(updateSQL)
      .withInput(completedString)
      .withInput(id);

   Error error = connection->execute(query);
   if (error)
   {
      return Unexpected(error);
   }

   AuditedJob originalJob = maybeJob.value();
   struct AuditedJob finalJob = {
      originalJob.id,
      AuditedJobStatus::COMPLETED,
      originalJob.userId,
      originalJob.launcherJobId,
      originalJob.launcherData,
      originalJob.storageUri,
      originalJob.createdTime
   };

   LOG_DEBUG_MESSAGE("Updated job in audit store: " + id + " to completed.");
   return finalJob;
}

core::Result<AuditedJob> AuditedJobStore::processJob(std::string id, std::string launcherData)
{
   core::Result<boost::optional<AuditedJob>> jobResult = getJobById(id);
   if (!jobResult)
   {
      return Unexpected(systemError(boost::system::errc::invalid_argument, "Error getting job: " + id, ERROR_LOCATION));
   }

   boost::optional<AuditedJob> maybeJob = jobResult.value();
   if (!maybeJob)
   {
      return Unexpected(systemError(boost::system::errc::invalid_argument, "Job not found: " + id, ERROR_LOCATION));
   }

   const auto connection = getConnection_();
   if (!connection)
   {
      return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
         "Failed to get database connection",
         ERROR_LOCATION));
   }

   std::string pendingString = statusToString(AuditedJobStatus::PENDING);
   std::string processingString = statusToString(AuditedJobStatus::PROCESSING);

   const char* updateSQL = R"(
      UPDATE audited_jobs
      SET status = :status, launcher_data = :launcherData
      WHERE id = :id AND status = :pendingStatus;
   )";

   database::Query query = connection->query(updateSQL)
      .withInput(processingString, "status")
      .withInput(launcherData, "launcherData")
      .withInput(id, "id")
      .withInput(pendingString, "pendingStatus");

   Error error = connection->execute(query);
   if (error)
   {
      return Unexpected(error);
   }

   int affectedRows = query.getAffectedRows();
   if (affectedRows == 0) {
      Error error = systemError(boost::system::errc::resource_unavailable_try_again,
         "Failed to update job " + id + " due to optimistic lock",
         ERROR_LOCATION);
      error.addProperty("already_locked", "true");
      return Unexpected(error);
   }

   AuditedJob originalJob = maybeJob.value();
   struct AuditedJob finalJob = {
      originalJob.id,
      AuditedJobStatus::PROCESSING,
      originalJob.userId,
      originalJob.launcherJobId,
      launcherData,
      originalJob.storageUri,
      originalJob.createdTime
   };

   LOG_DEBUG_MESSAGE("Updated job in audit store: " + id + " to processing.");
   return finalJob;
}

core::Error AuditedJobStore::deleteJob(const std::string id)
{
   const auto connection = getConnection_();
   if (!connection)
   { 
      return systemError(boost::system::errc::resource_unavailable_try_again,
            "Failed to get database connection",
            ERROR_LOCATION);
   }

   const char* deleteSQL = R"(
      DELETE FROM audited_jobs
      WHERE id = :id
   )";

   database::Query query = connection->query(deleteSQL)
      .withInput(id);

   Error error = connection->execute(query);
   if (error)
   {
      return systemError(boost::system::errc::resource_unavailable_try_again,
         "Failed to delete job " + id + ": " + error.asString(),
         ERROR_LOCATION);
   }

   LOG_DEBUG_MESSAGE("Deleted job from audit store: " + id);
   
   return Success();
}

core::Result<std::vector<AuditedJob>> AuditedJobStore::listUsersJobs(int userId)
{
   const auto connection = getConnection_();
   if (!connection)
   {
     return Unexpected(
        systemError(boost::system::errc::resource_unavailable_try_again,
                    "Failed to get database connection",
                    ERROR_LOCATION));
   }

   std::string selectSQL = BASE_SELECT + " WHERE user_id = :userId";

   auto query = connection->query(selectSQL)
       .withInput(userId);

   Rowset rows;
   Error error = connection->execute(query, rows);
   if (error)
   {
      return Unexpected(error);
   }

   std::vector<AuditedJob> jobs;
   for (const auto& row : rows)
   {
      core::Result <AuditedJob> jobResult = rowToJob(row);
      if (!jobResult)
      { 
         return Unexpected(jobResult.error());
      }
      jobs.emplace_back(jobResult.value());
   }

   return jobs;
}

core::Result<std::vector<AuditedJob>> AuditedJobStore::listUsersJobsPaginated(const int userId,
                                                                              const int offset,
                                                                              const int limit)
{
   const auto connection = getConnection_();
   if (!connection)
   {
      return Unexpected(
         systemError(boost::system::errc::resource_unavailable_try_again,
                     "Failed to get database connection",
                     ERROR_LOCATION));
   }

   std::string selectSQL = BASE_SELECT + 
                           " WHERE user_id = :userId "
                           "ORDER BY created DESC "
                           "LIMIT :limit OFFSET :offset";

   auto query = connection->query(selectSQL)
       .withInput(userId)
       .withInput(limit)
       .withInput(offset);

   Rowset rows;
   Error error = connection->execute(query, rows);
   if (error)
   {
      return Unexpected(error);
   }

   std::vector<AuditedJob> jobs;
   for (const auto& row : rows)
   {
      core::Result <AuditedJob> jobResult = rowToJob(row);
      if (!jobResult)
      {
         return Unexpected(jobResult.error());
      }
      jobs.emplace_back(jobResult.value());
   }

   return jobs;
}

core::Result<std::vector<AuditedJob>> AuditedJobStore::listDeletableJobs(int daysOld)
{
   const auto connection = getConnection_();
   if (!connection)
   {
      return Unexpected(systemError(boost::system::errc::resource_unavailable_try_again,
         "Failed to get database connection",
         ERROR_LOCATION));
   }

   std::string selectSQL = BASE_SELECT;
   if (daysOld > 0)
   {
      // postgres + sqlite have different syntax for date arithmetic - this handles both cases the input is an int so it's just handled through string concatenation
      // rather then parameterized queries
      std::string dateClause = connection->driver() == Driver::Sqlite ? 
         "created < datetime('now', '-" + std::to_string(daysOld) + " days' )" : 
         "TO_TIMESTAMP(created, 'YYYY-MM-DD\"T\"HH24:MI:SS\"Z\"') < CURRENT_TIMESTAMP - INTERVAL '" + std::to_string(daysOld) + " days'";
      selectSQL += " WHERE " + dateClause;
   }

   auto query = connection->query(selectSQL);

   database::Rowset rows;
   Error error = connection->execute(query, rows);
   if (error)
   {
      return Unexpected(error);
   }

   std::vector<AuditedJob> jobs;
   for (const auto& row : rows)
   {
      core::Result <AuditedJob> jobResult = rowToJob(row);
      if (!jobResult)
      {
         return Unexpected(jobResult.error());
      }
      jobs.emplace_back(jobResult.value());
   }

   return jobs;
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
