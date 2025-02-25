/*
 * AuditDetailsStore.hpp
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

#ifndef AUDIT_DETAILS_STORE_HPP
#define AUDIT_DETAILS_STORE_HPP

#include "OutputFileStorage.hpp"
 
namespace rstudio {
namespace server {
namespace audited_jobs {
 
struct AuditDetails {
   const std::string jobId;
   const std::string jobOutput;
   const std::string jobOutputErr;
   const std::string checksum;
   const std::string environmentSummary;

   bool operator==(const AuditDetails& other) const
   {
      return jobId == other.jobId && jobOutput == other.jobOutput &&
             jobOutputErr == other.jobOutputErr && checksum == other.checksum &&
             environmentSummary == other.environmentSummary;
   }
 };

/**
 * @brief Retrieves the audit details for a given job.
 * 
 * @param jobId The identifier of the job for which to retrieve audit details.
 * @return core::Result<AuditDetails> A result object containing the audit details
 * of the specified job, or an error if the details could not be retrieved.
 */
core::Result<AuditDetails> getAuditDetails(const std::string& jobId);

/**
 * @brief Stores the audit details for a given job.
 * 
 * @param jobId The unique identifier of the job.
 * @param details The audit details to be stored.
 * @return core::Error indicating the success or failure of the operation.
 */
core::Error storeAuditDetails(const std::string& jobId,
                              const AuditDetails details);

/**
 * @brief Initializes the AuditDetailsStore.
 * 
 * This function sets up the necessary resources and state for the 
 * AuditDetailsStore to operate. It must be called before any other 
 * operations are performed on the AuditDetailsStore.
 * 
 * @return core::Error Returns an error code indicating the success or 
 * failure of the initialization process.
 */
core::Error initialize();

} // namespace audited_jobs
} // namespace server
} // namespace rstudio

#endif
