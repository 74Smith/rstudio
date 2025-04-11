/*
 * AuditedJob.hpp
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

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/json/Json.hpp>
#include <core/Result.hpp>

#include <boost/optional.hpp>

#include <string>

#ifndef AUDITED_JOB_HPP
#define AUDITED_JOB_HPP
   
using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace audited_jobs {

enum AuditedJobStatus
{
   PENDING, // The default status of a new job. This is pending until the job is finished in launcher.
   COMPLETED, // When the job is finished in launcher - and the files are ported over - the job ends up in this status.
   PROCESSING, // The job is in the process of being completed. This is used when the job is being processed in the audit store.
};

inline std::string statusToString(AuditedJobStatus status)
{
   switch (status)
   {
      case AuditedJobStatus::PROCESSING:
         return "processing";
      case AuditedJobStatus::PENDING:
         return "pending";
      case AuditedJobStatus::COMPLETED:
         return "completed";
   }
   return std::string();
}

inline core::Result<AuditedJobStatus> stringToStatus(const std::string& statusStr)
{
   if (statusStr == "pending")
      return AuditedJobStatus::PENDING;
   else if (statusStr == "completed")
      return AuditedJobStatus::COMPLETED;
   else if (statusStr == "processing")
      return AuditedJobStatus::PROCESSING;

   return Unexpected(systemError(boost::system::errc::invalid_argument, "Invalid AuditedJobStatus string: " + statusStr, ERROR_LOCATION));
}

struct AuditedJob {
   std::string id;
   AuditedJobStatus status;
   int userId;
   std::string launcherJobId;
   boost::optional<std::string> launcherData;
   boost::optional<std::string> storageUri;
   boost::posix_time::ptime createdTime;
};

inline core::Result<json::Object> launcherDataToJson(const AuditedJob& auditedJob)
{
   if (!auditedJob.launcherData)
   {
      return Unexpected(systemError(boost::system::errc::invalid_argument, "AuditedJob does not have launcherData", ERROR_LOCATION));
   }

   json::Object parsedData;
   Error err = parsedData.parse(*auditedJob.launcherData);
   if (err)
   {
      return Unexpected(err);
   }
   return parsedData;
}

inline core::Result<core::FilePath> storageUriToFilePath(const AuditedJob& auditedJob)
{
   if (!auditedJob.storageUri)
      return Unexpected(systemError(boost::system::errc::invalid_argument, "AuditedJob does not have storageUri", ERROR_LOCATION));

   std::string storageUri = auditedJob.storageUri.value();
   if (storageUri.empty())
      return Unexpected(systemError(boost::system::errc::invalid_argument, "AuditedJob storageUri is empty", ERROR_LOCATION));

   // Remove the "file://" prefix if it exists
   const std::string filePrefix = "file://";
   bool hasPrefix = (storageUri.compare(0, filePrefix.length(), filePrefix) == 0);

   return core::FilePath(hasPrefix ? storageUri.substr(filePrefix.length()) : storageUri);
}

}
}
}

#endif // AUDITED_JOB_HPP
