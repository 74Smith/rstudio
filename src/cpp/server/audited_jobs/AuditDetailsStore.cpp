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
#include <core/PeriodicCommand.hpp>
#include <server/ServerScheduler.hpp>
#include <server/session/ServerSessionRpc.hpp>
#include <core/system/Crypto.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/FileSerializer.hpp>
#include <server/gatekeeper/FeatureGating.hpp>

#include "AuditDetailsStore.hpp"
#include "OutputFileStorage.hpp"
#include "../load_balancer/LoadBalancer.hpp"
#include "ServerAuditedJobs.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace audited_jobs {

namespace {

static constexpr const char* kScriptOutputPath = "audit_data/script_output";
static constexpr const char* kEnvironmentOutputPath = "audit_data/environment";
static constexpr const char* kSignature = "signature.bin";
static constexpr const char* kEnvSummary= "summary.json";
static constexpr const char* kJobOutput = "job.out";
static constexpr const char* kUserDefinedData = "user_defined_data.json";

core::FilePath s_auditDetailsUri;
const std::string storageUriPrefix = "file://";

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

      if (fileMode != core::FileMode::USER_READ_WRITE_EXECUTE)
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
      error = s_auditDetailsUri.changeFileMode(core::FileMode::USER_READ_WRITE_EXECUTE);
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

core::Result<AuditDetails> getAuditDetails(const std::string& rootJobPath)
{
   core::FilePath scriptOutputPath = core::FilePath(rootJobPath).completePath(kScriptOutputPath);
   core::FilePath envOutputPath = core::FilePath(rootJobPath).completePath(kEnvironmentOutputPath);

   auto result = s_fileStorage.getJobOutput(kSignature, scriptOutputPath.getAbsolutePath());
   if (!result)
   {
      return Unexpected(result.error());
   }
   std::string signature = result.value();

   result = s_fileStorage.getJobOutput(kEnvSummary, envOutputPath.getAbsolutePath());
   if (!result)
   {
      return Unexpected(result.error());
   }
   std::string envSummary = result.value();

   result = s_fileStorage.getJobOutput(kJobOutput, scriptOutputPath.getAbsolutePath());
   if (!result)
   {
      return Unexpected(result.error());
   }
   std::string jobOutput = result.value();

   result = s_fileStorage.getJobOutput(kUserDefinedData, scriptOutputPath.getAbsolutePath());
   if (!result)
   {
      return Unexpected(result.error());
   }
   std::string userDefinedData = result.value();

   return AuditDetails{jobOutput, signature, envSummary, userDefinedData};
}

core::Error storeAuditDetails(const std::string& rootJobPath,
                              const AuditDetails details)
{
   core::FilePath rootJobFilePath = core::FilePath(rootJobPath);
   core::Error error = rootJobFilePath.ensureDirectory();
   if (error)
      return error;

   core::FilePath scriptOutputPath = core::FilePath(rootJobPath).completePath(kScriptOutputPath);
   error = scriptOutputPath.ensureDirectory();
   if (error)
      return error;

   core::FilePath envOutputPath = core::FilePath(rootJobPath).completePath(kEnvironmentOutputPath);
   error = envOutputPath.ensureDirectory();
   if (error)
      return error;

   if (details.signature != "")
   {
      error = s_fileStorage.storeJobOutput(kSignature,
                                           scriptOutputPath.getAbsolutePath(),
                                           details.signature);
      if (error)
         return error;
   }

   if (details.environmentSummary != "")
   {
      error = s_fileStorage.storeJobOutput(kEnvSummary,
                                           envOutputPath.getAbsolutePath(),
                                           details.environmentSummary);
      if (error)
         return error;
   }

   if (details.jobOutput != "") {
      error = s_fileStorage.storeJobOutput(kJobOutput,
                                           scriptOutputPath.getAbsolutePath(),
                                           details.jobOutput);
      if (error)
         return error;
   }

   if (details.userDefinedData != "") {
      error = s_fileStorage.storeJobOutput(kUserDefinedData,
                                           scriptOutputPath.getAbsolutePath(),
                                           details.userDefinedData);
      if (error)
         return error;
   }

   return core::Success();
}

core::Error deleteAuditDetails(const FilePath& rootJobPath) {
   core::Error error = rootJobPath.removeIfExists();
   if (error)
      return error;

   LOG_DEBUG_MESSAGE("Deleted audit details for job: " + rootJobPath.getAbsolutePath());

   return core::Success();
}

bool deleteOldAuditedJobs()
{
   if (!getServerBoolOption(kAuditedJobs))
   {
      LOG_DEBUG_MESSAGE("Delete Old Audited Job - disabled stopping monitoring old audited jobs.");
      return false;
   } else {
      LOG_DEBUG_MESSAGE("Delete Old Audited Job - deleting old audited jobs.");
   }

   int daysOld = getServerIntOption(kAuditedJobsDeletionExpiry, 90);
   core::Result<std::vector<AuditedJob>> oldAuditedJobs = auditedJobStore().listDeletableJobs(daysOld);
   if (!oldAuditedJobs)
   {
      Error error = oldAuditedJobs.error();
      error.addProperty("description", "Failed to list deletable audited jobs.");
      LOG_ERROR(error);
      return true;
   }

   if (oldAuditedJobs.value().empty())
   {
      LOG_DEBUG_MESSAGE("Delete Old Audited Job - No old audited jobs to delete.");
   } else {
      LOG_DEBUG_MESSAGE("Delete Old Audited Job - Deleting " + std::to_string(oldAuditedJobs.value().size()) + " old audited jobs.");
   }

   for (const AuditedJob& job : oldAuditedJobs.value())
   {
      // this isn't done with locking but it's probably fine - both calls succeed if the deletion has 
      // already happened.
      core::Error error = auditedJobStore().deleteJob(job.id);
      if (error)
      {
         error.addProperty("description", "Failed to delete audited job " + job.id);
         LOG_ERROR(error);
      }

      if (!job.storageUri)
      {
         LOG_DEBUG_MESSAGE("Delete Old Audited Job - No storage for job " + job.id + " skipping cleaning up file system.");
         continue;
      }

      core::Result<FilePath> filePath = storageUriToFilePath(job);
      if (!filePath)
      {
         error = filePath.error();
         error.addProperty("description", "Failed to convert audited job storage URI to file path for job " + job.id);
         LOG_ERROR(error);
         continue;
      }

      error = deleteAuditDetails(filePath.value());
      if (error)
      {
         error.addProperty("description", "Failed to delete audited job output " + job.storageUri.value());
         LOG_ERROR(error);
      }

   }

   return true;
}

void writeErrorResponse(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   const Error& error)
{
  LOG_ERROR(error);
  json::JsonRpcResponse response;
  response.setError(error);
  json::setJsonRpcResponse(response, &(pConnection->response()));
  pConnection->writeResponse();
}

void submitAuditDetails(const std::string& username, boost::shared_ptr<core::http::AsyncConnection> pConnection) {
   Error error;
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::Audited_Jobs, &error)) {
      LOG_DEBUG_MESSAGE("Audited jobs is not allowed at current license level.");
      writeErrorResponse(pConnection, error);
   }

   if (!getServerBoolOption(kAuditedJobs))
   {
      LOG_DEBUG_MESSAGE("Audited jobs is not enabled.");
      error = core::Error(boost::system::errc::permission_denied,
                  "Audited jobs is not enabled.", ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   json::JsonRpcRequest request;
   error = json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   if (pConnection->request().method() != "POST" || request.method != "/audited_jobs_details")
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid request method: " + pConnection->request().method() +
                  " " + request.method, ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   json::Object environmentSummary;
   json::Array userDefinedAuditDetails;
   std::string auditedJobId;

   json::Object params = request.params[0].getObject();

   error = json::readObject(params,
      "audited_job_id", auditedJobId,
       "environment_summary", environmentSummary,
       "user_defined_audit_details", userDefinedAuditDetails);

   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   if (auditedJobId.empty())
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Missing audited_job_id parameter", ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   LOG_DEBUG_MESSAGE("Audit Details Callback - Received request for audit details for job: " + auditedJobId);
   
   // get the job from the audited job store and verify that this request looks valid
   core::Result<boost::optional<AuditedJob>> jobResult = auditedJobStore().getJobById(auditedJobId, username /* withOwnerUsername */);
   if (!jobResult)
   {
      writeErrorResponse(pConnection, jobResult.error());
      return;
   }

   boost::optional<AuditedJob> maybeJob = jobResult.value();
   if (!maybeJob)
   {
      writeErrorResponse(pConnection, systemError(boost::system::errc::invalid_argument, "Job not found " + auditedJobId + " and user " + username, ERROR_LOCATION));
      return;
   }

   AuditedJob job = maybeJob.value();
   if (job.status != AuditedJobStatus::PENDING)
   {
      writeErrorResponse(pConnection, systemError(boost::system::errc::invalid_argument, "Job " + auditedJobId + " is not in a pending state.", ERROR_LOCATION));
      return;
   }

   // store the audit details
   AuditDetails details{"", "", environmentSummary.write(), userDefinedAuditDetails.write()};
   if (!job.storageUri) {
      writeErrorResponse(pConnection, systemError(boost::system::errc::invalid_argument, "Audit Details Callback - Job " + auditedJobId + " storageUri is not initialized.", ERROR_LOCATION));
      return;
   }
   
   std::string storagePath = job.storageUri.value();
   boost::algorithm::erase_head(storagePath, storageUriPrefix.length());
   
   error = storeAuditDetails(storagePath, details);
   if (error)
   {
      error.addProperty("description", "Error storing audit details for job: " + auditedJobId);
      writeErrorResponse(pConnection, error);
      return;
   }

   json::JsonRpcResponse response;
   response.setField("status", "success");
   response.setResult(true);
   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();

   LOG_DEBUG_MESSAGE("Audit Details Callback - Stored audit details for job: " + auditedJobId);
}


core::Error initializeStore()
{
   // get the base URI for the audited job output storage
   std::string uri = getServerStringOption(kAuditedJobsStoragePath);
   s_auditDetailsUri = core::FilePath(uri);

   // cache server user information
   core::Error error = system::User::getUserFromIdentifier(server::options().serverUser(),
                                                           s_serverUser);

   session_rpc::addHttpProxyHandler("/audited_jobs_details",  boost::bind(&submitAuditDetails, _1, _2));     

   if (error)
   {
      return systemError(
         boost::system::errc::not_supported,
         "Unable to initialize audited job output storage at " + s_auditDetailsUri.getAbsolutePath(),
         error,
         ERROR_LOCATION);
   }

   // validate the storage location
   error = isValid();
   if (error)
   {
      return systemError(
         boost::system::errc::not_supported,
         "Unable to initialize audited job output storage at " + s_auditDetailsUri.getAbsolutePath(),
         error,
         ERROR_LOCATION);
   }

   LOG_DEBUG_MESSAGE("Audited jobs initialized with storage location: " +
                     s_auditDetailsUri.getAbsolutePath());
   

   int secondBetweenRuns = getServerIntOption(kAuditedJobsDeletionFrequency, 3600);
   // schedule backgroun job to delete old audited jobs
   scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(
      new PeriodicCommand(boost::posix_time::seconds(secondBetweenRuns),
                          boost::bind(deleteOldAuditedJobs),
                          false)));

   // initialize public + private signing keys if not already set.
   if (isOptionDefault(kAuditedJobsPrivateKeyPath) && isOptionDefault(kAuditedJobsPublicKeyPaths))
   {
      FilePath privateKeyPath = getServerPathOption(kAuditedJobsPrivateKeyPath);
      FilePath publicKeyPath = getServerPathOption(kAuditedJobsPublicKeyPaths);

      std::string privateKey;
      std::string publicKey;
      Error error = core::system::crypto::generateRsaKeyPair(&publicKey, &privateKey);
      if (error) {
         LOG_ERROR_MESSAGE("Unable to generate RSA key pair for audited job signing keys: " + error.getSummary());
      } else {
         if (!privateKeyPath.exists())
         {
            error = core::writeStringToFile(privateKeyPath, privateKey);
            if (error) {
               LOG_ERROR_MESSAGE("Unable to write private key to file: " + error.getSummary());
               return error;
            }

            // chown the private key to the server user
            error = privateKeyPath.changeOwnership(s_serverUser);
            if (error) {
               LOG_ERROR_MESSAGE("Unable to change ownership of private key file: " + error.getSummary());
               return error;
            }

            // set the private key to be read/write for the server user only
            error = privateKeyPath.changeFileMode(core::FileMode::USER_READ_WRITE);
            if (error) {
               LOG_ERROR_MESSAGE("Unable to change permissions of private key file: " + error.getSummary());
               return error;
            }

         } else {
            LOG_DEBUG_MESSAGE("Audited job signing private key already exists, not overwriting.");
         }

         if (!publicKeyPath.exists())
         {
            error = core::writeStringToFile(publicKeyPath, publicKey);
            if (error) {
               LOG_ERROR_MESSAGE("Unable to write public key to file: " + error.getSummary());
               return error;
            }

            // chown the public key to the server user
            error = publicKeyPath.changeOwnership(s_serverUser);
            if (error) {
               LOG_ERROR_MESSAGE("Unable to change ownership of public key file: " + error.getSummary());
               return error;
            }

         } else {
            LOG_DEBUG_MESSAGE("Audited job signing public key already exists, not overwriting.");
         }
      }
   } else {
      LOG_DEBUG_MESSAGE("Audited job signing keys are explicitly set using them.");
   }

   // initialize load balancer audited jobs key - this needs to happen after a missing key is created otherwise we don't pick up the newly created key.
   load_balancer::initAuditedJobsKey();

   return Success();
}


std::string getDefaultJobAuditDetailsPath(const std::string& jobId){
   return s_auditDetailsUri.completePath(jobId).getAbsolutePath();
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
