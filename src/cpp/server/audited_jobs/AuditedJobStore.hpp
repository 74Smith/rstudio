/*
 * AuditedJobStore.hpp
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

#ifndef AUDITED_JOB_STORE_HPP
#define AUDITED_JOB_STORE_HPP

#include <string>
#include <ctime>

#include <core/Result.hpp>
#include <core/Database.hpp>
#include "AuditedJob.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace audited_jobs {

// audited job
static constexpr const char* kAuditedJobTag = "pwb-audited-job";
static constexpr const char* kAuditedJobIdTag = "pwb-audited-job-id";

class IAuditedJobStore
{
 public:
   virtual ~IAuditedJobStore() = default;

   /**
    * @brief Creates a new job in the database.
    *
    * @param auditedJobId The id that should be used for the job in the job store.
    * @param launcherJobId The id of the job in the launcher
    * @param userName The username of the user who created the job
    * @param storageUri The uri of the storage location for the job
    * @return A Result containing the created job
   */
   virtual core::Result<AuditedJob> createJob(const std::string& auditedJobId,
                                              const std::string& launcherJobId,
                                              const std::string& userName,
                                              const std::string& storageUri) = 0;

   /**
    * @brief Sets a job in the database to processing. This works through optomistic
    * locking by moving a pending job to processing.
    *
    * @param id The id of the job to update
    * @param launcherData The data to update the job with
    * @return A Result containing the updated job
   */
   virtual core::Result<AuditedJob> processJob(std::string id, std::string launcherData) = 0;
 
   /**
    * @brief Sets a job in the database to completed.
    *
    * @param id The id of the job to update
    *
    * @return A Result containing the updated job
   */
   virtual core::Result<AuditedJob> completeJob(std::string id) = 0;
   
   /**
    * @brief Deletes a job from the database.
    *
    * @param id The id of the job to delete
    * @return An Error if the job could not be deleted
   */
   virtual core::Error deleteJob(const std::string id) = 0;

   /**
    * @brief Lists all jobs for a user.
    *
    * @param userId The id of the user to list jobs for
    * @return A Result containing a vector of jobs
   */
   virtual core::Result<std::vector<AuditedJob>> listUsersJobs(int userId) = 0;
   
   /**
    * @brief Lists jobs for a user with pagination.
    *
    * @param userId The id of the user to list jobs for
    * @param offset The starting index for the query
    * @param limit The maximum number of jobs to return
    * @return A Result containing a vector of jobs
    */
   virtual core::Result<std::vector<AuditedJob>> listUsersJobsPaginated(const int userId,
                                                                        const int offset,
                                                                        const int limit) = 0;

   /**
    * @brief Lists all deletable jobs.
    *
    * @param daysOld The number of days old a job must be to be deletable
    * @return A Result containing a vector of jobs
   */
   virtual core::Result<std::vector<AuditedJob>> listDeletableJobs(int daysOld) = 0;

   /**
    * @brief Gets a job by its id.
    *
    * @param id The id of the job to get
    * @param withOwnerUsername Return only jobs with the specified owner
    * @return A Result containing the job
   */
   virtual core::Result<boost::optional<AuditedJob>> getJobById(const std::string& id,
                                                                const std::string withOwnerUsername = "") = 0;

   /**
    * @brief Gets a job by its launcher job id.
    *
    * @param launcherJobId The job id returned by launcher.
    * @return A Result containing the job
   */
   virtual core::Result<boost::optional<AuditedJob>> getJobByLauncherJobId(const std::string& launcherJobId) = 0;
};

class AuditedJobStore : public IAuditedJobStore
{
public:
   /**
    * @brief Constructs an AuditedJobStore.
    * 
    * @param getConnection A function that returns a connection to the database
    * 
   */
   AuditedJobStore(core::database::DatabaseConnectionFactory getConnection);

   virtual core::Result<AuditedJob> createJob(const std::string& auditedJobId,
                                              const std::string& launcherJobId,
                                              const std::string& userName,
                                              const std::string& storageUri) override;

   virtual core::Result<AuditedJob> processJob(std::string id, std::string launcherData) override;

   virtual core::Result<AuditedJob> completeJob(std::string id) override;

   virtual core::Error deleteJob(const std::string id) override;

   virtual core::Result<std::vector<AuditedJob>> listUsersJobs(int userId) override;

   virtual core::Result<std::vector<AuditedJob>> listUsersJobsPaginated(const int userId,
                                                                        const int offset,
                                                                        const int limit) override;
   
   virtual core::Result<std::vector<AuditedJob>> listDeletableJobs(int daysOld) override;

   virtual core::Result<boost::optional<AuditedJob>> getJobById(const std::string& id,
                                                                const std::string withOwnerUsername = "") override;

   virtual core::Result<boost::optional<AuditedJob>> getJobByLauncherJobId(const std::string& launcherJobId) override;
private:
   core::database::DatabaseConnectionFactory getConnection_;
};

} // namespace audited_job
} // namespace server
} // namespace rstudio

#endif // AUDITED_JOB_STORE_HPP
