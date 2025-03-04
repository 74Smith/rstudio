/*
 * AuditDetailsStore.cpp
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

#include <core/Log.hpp>

#include <shared_core/FilePath.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include "AuditDetailsStore.hpp"
#include "OutputFileStorage.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace audited_jobs {

namespace {

static constexpr const char* kScriptOutputPath = "audit_data/script_output";
static constexpr const char* kEnvOutputPath = "audit_data/environment";
static constexpr const char* kChecksum = "checksum.txt";
static constexpr const char* kEnvSummary= "summary.txt";
static constexpr const char* kJobOutput = "stdout.out";
static constexpr const char* kJobErrOutput = "stderr.out";

core::FilePath s_auditDetailsUri;

system::User s_serverUser;

OutputFileStorage s_fileStorage;

core::Error isValid()
{
   if (s_auditDetailsUri.isEmpty())
   {
      return systemError(
         boost::system::errc::not_supported,
         "Location of audited job output storage is not set",
         ERROR_LOCATION
      );
   }

   if (s_auditDetailsUri.exists())
   {
      if (!s_auditDetailsUri.isDirectory())
      {
         return systemError(
            boost::system::errc::not_supported,
            "Audited job output storage must be a directory",
            ERROR_LOCATION
         );
      }

      // Validate owner and permissions, but if existing owner does not match the current server
      // user, and permissions do not match expected, we should error instead of changing it given
      // the sensitivity of the data.
      std::string owner;
      core::Error error = s_auditDetailsUri.getFileOwner(&owner);
      if (error)
      {
         return systemError(
            boost::system::errc::not_supported,
            "Failed to verify owner of audited job output storage: " +
               s_auditDetailsUri.getAbsolutePath(),
            error,
            ERROR_LOCATION
         );
      }

      if (owner != s_serverUser.getUsername())
      {
         return systemError(
            boost::system::errc::not_supported,
            "Audited job output storage should be owned by the server user: " +
               s_serverUser.getUsername(),
            ERROR_LOCATION
         );
      }

      core::FileMode fileMode;
      error = s_auditDetailsUri.getFileMode(fileMode);
      if (error)
      {
         return systemError(
            boost::system::errc::not_supported,
            "Failed to verify permissions of audited job output storage: " +
               s_auditDetailsUri.getAbsolutePath(),
            error,
            ERROR_LOCATION
         );
      }

      if (fileMode != core::FileMode::USER_READ_WRITE)
      {
         return systemError(
            boost::system::errc::not_supported,
            "Audited job output storage does not have the correct permissions",
            ERROR_LOCATION
         );
      }

   }
   else
   {
      // try to create it
      core::Error error = s_auditDetailsUri.ensureDirectory();
      if (error)
      {
         return systemError(
            boost::system::errc::not_supported,
            "Failed to create audited job output storage",
            error,
            ERROR_LOCATION
         );
      }
      error = s_auditDetailsUri.changeOwnership(s_serverUser);
      if (error)
      {
         return systemError(
            boost::system::errc::not_supported,
            "Failed to change owner of audited job output storage",
            error,
            ERROR_LOCATION
         );
      }
      error = s_auditDetailsUri.changeFileMode(core::FileMode::USER_READ_WRITE);
      if (error)
      {
         return systemError(
            boost::system::errc::not_supported,
            "Failed to change permissions of audited job output storage",
            error,
            ERROR_LOCATION
         );
      }
   }

   return core::Success();
}

} // anonymous namespace

core::Result<AuditDetails> getAuditDetails(const std::string& jobId)
{
   core::FilePath uri = s_auditDetailsUri.completePath(jobId + kScriptOutputPath);
   auto result = s_fileStorage.getJobOutput(jobId, kChecksum, uri.getAbsolutePath());
   if (!result)
   {
      return Unexpected(result.error());
   }
   std::string checksum = result.value();

   uri = s_auditDetailsUri.completePath(jobId + kEnvOutputPath);
   result = s_fileStorage.getJobOutput(jobId, kEnvSummary, uri.getAbsolutePath());
   if (!result)
   {
      return Unexpected(result.error());
   }
   std::string envSummary = result.value();

   uri = s_auditDetailsUri.completePath(jobId);
   result = s_fileStorage.getJobOutput(jobId, kJobOutput, uri.getAbsolutePath());
   if (!result)
   {
      return Unexpected(result.error());
   }
   std::string jobOutput = result.value();

   result = s_fileStorage.getJobOutput(jobId, kJobErrOutput, uri.getAbsolutePath());
   if (!result)
   {
      return Unexpected(result.error());
   }
   std::string jobOutputErr = result.value();

   return AuditDetails{jobId, jobOutput, jobOutputErr, checksum, envSummary};
}

core::Error storeAuditDetails(const std::string& jobId,
                              const AuditDetails details)
{
   core::FilePath uri = s_auditDetailsUri.completePath(jobId + kScriptOutputPath);
   core::Error error = uri.ensureDirectory();
   if (error)
      return error;

   error = s_fileStorage.storeJobOutput(jobId,
                                        kChecksum,
                                        details.checksum,
                                        uri.getAbsolutePath());
   if (error)
      return error;

   uri = s_auditDetailsUri.completePath(jobId + kEnvOutputPath);
   error = uri.ensureDirectory();
   if (error)
      return error;

   error = s_fileStorage.storeJobOutput(jobId,
                                        kEnvSummary,
                                        details.environmentSummary,
                                        uri.getAbsolutePath());
   if (error)
      return error;

   uri = s_auditDetailsUri.completePath(jobId);
   error = uri.ensureDirectory();
   if (error)
      return error;

   error = s_fileStorage.storeJobOutput(jobId,
                                        kJobOutput,
                                        details.jobOutput,
                                        uri.getAbsolutePath());
   if (error)
      return error;

   error = s_fileStorage.storeJobOutput(jobId,
                                        kJobErrOutput,
                                        details.jobOutputErr,
                                        uri.getAbsolutePath());
   if (error)
      return error;

   return core::Success();
}

core::Error initialize()
{
   // cache server user information
   core::Error error = system::User::getUserFromIdentifier(server::options().serverUser(),
                                                           s_serverUser);
   if (error)
   {
      return systemError(
         boost::system::errc::not_supported,
         "Unable to initialize audited job output storage",
         error,
         ERROR_LOCATION);
   }

   // get the base URI for the audited job output storage
   std::string uri = getServerStringOption(kAuditedJobsStoragePath);
   s_auditDetailsUri = core::FilePath(uri);

   // validate the storage location
   error = isValid();
   if (error)
   {
      return systemError(
         boost::system::errc::not_supported,
         "Unable to initialize audited job output storage",
         error,
         ERROR_LOCATION);
   }

   LOG_DEBUG_MESSAGE("Audited jobs initialized with storage location: " +
                     s_auditDetailsUri.getAbsolutePath());
   
   return Success();
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
