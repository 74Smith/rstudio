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
   const std::string jobOutput;
   const std::string signature;
   const std::string environmentSummary;
   const std::string userDefinedData;
   
   bool operator==(const AuditDetails& other) const {
      return jobOutput == other.jobOutput &&
             signature == other.signature &&
             environmentSummary == other.environmentSummary;
   }
 };

/**
 * @brief Retrieves the audit details for a given job.
 * 
 * @param rootJobPath Path to where the job is stored on disk.
 * @return core::Result<AuditDetails> A result object containing the audit details
 * of the specified job, or an error if the details could not be retrieved.
 */
core::Result<AuditDetails> getAuditDetails(const std::string& rootJobPath);

/**
 * @brief Stores the audit details for a given job.
 * 
 * @param rootJobPath Path to where the job is stored on disk.
 * @param details The audit details to be stored.
 * @return core::Error indicating the success or failure of the operation.
 */
core::Error storeAuditDetails(const std::string& rootJobPath,
                              const AuditDetails details);

/**
   * @brief Retrieves the default path to the audit details file for a given job.
   * 
   * @param jobId The ID of the job for which the audit details path is to be retrieved.
   * @return std::string The path to the root 
   */

std::string getDefaultJobAuditDetailsPath(const std::string& jobId);

/**
 * @brief Deletes the audit details for a given job.
 *
 * @param rootJobPath The root path of the job for which to delete audit details.
 * @return core::Error indicating the success or failure of the operation.
 */
core::Error deleteAuditDetails(const core::FilePath& rootJobPath);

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
core::Error initializeStore();

} // namespace audited_jobs
} // namespace server
} // namespace rstudio

#endif
