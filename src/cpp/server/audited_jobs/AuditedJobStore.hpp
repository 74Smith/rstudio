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

class AuditedJobStore 
{
public:
   /**
    * @brief Creates a new job in the database
    *
    * @param launcherJobId The id of the job in the launcher
    * @param userName The username of the user who created the job
    * @return A Result containing the created job
   */
   virtual core::Result<AuditedJob> createJob(const std::string& launcherJobId, const std::string& userName);
 
   /**
    * @brief Updates a job in the database
    *
    * @param id The id of the job to update
    * @param launcherData The data to update the job with
    * @param status The new status of the job.
    * @return A Result containing the updated job
   */
   virtual core::Result<AuditedJob> updateJob(std::string id, std::string launcherData, AuditedJobStatus status, std::string storageUri);

   /**
    * @brief Deletes a job from the database
    *
    * @param id The id of the job to delete
    * @return An Error if the job could not be deleted
   */
   virtual core::Error deleteJob(const std::string id);
 
   /**
    * @brief Lists all jobs for a user
    *
    * @param userId The id of the user to list jobs for
    * @return A Result containing a vector of jobs
   */
   virtual core::Result<std::vector<AuditedJob>> listUsersJobs(int userId);
  
   /**
    * @brief Lists all deletable jobs
    *
    * @param daysOld The number of days old a job must be to be deletable
    * @return A Result containing a vector of jobs
   */
   virtual core::Result<std::vector<AuditedJob>> listDeletableJobs(int daysOld);
  
   /**
    * @brief Gets a job by its id
    *
    * @param id The id of the job to get
    * @return A Result containing the job
   */
   virtual core::Result<boost::optional<AuditedJob>> getJobById(const std::string& id);

   /**
    * @brief Constructs a AuditedJobStore
    * 
    * @param getConnection A function that returns a connection to the database
    * 
   */
   AuditedJobStore(core::database::DatabaseConnectionFactory getConnection);

private:
   core::database::DatabaseConnectionFactory getConnection_;
};

AuditedJobStore& auditedJobStore();

} // namespace audited_job
} // namespace server
} // namespace rstudio

#endif // AUDITED_JOB_STORE_HPP
