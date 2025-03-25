/*
 * GetAuditedJobOutputApi.cpp
 *
 * Copyright (C) 2025 by Posit, PBC
 *
 * Unless you have received this program directly from Posit pursuant
 * to the terms of a commercial license agreement with Posit, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "WorkbenchApi.hpp"

#include <server/gatekeeper/FeatureGating.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include "../ServerJobLauncher.hpp"
#include "../ServerJobLauncherRpc.hpp"
#include "../audited_jobs/AuditDetailsStore.hpp"
#include "../audited_jobs/AuditedJob.hpp"
#include "../audited_jobs/AuditedJobStore.hpp"

using namespace rstudio::server::audited_jobs;

namespace rstudio {
namespace server {
namespace api {

void handleGetAuditedJobOutputRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest request;

   Error error;
   if (getServerBoolOption(kAuditedJobs) == false)
   {
      error = core::Error(boost::system::errc::permission_denied,
                          "Audited jobs is not enabled.",
                          ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   error = json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   if (pConnection->request().method() != "POST" || request.method != kMethodGetAuditedJobOutput)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid request method: " + pConnection->request().method() +
                  " " + request.method, ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   json::Object params = request.kwparams;
   std::string auditedJobId;
   std::string requestUser;

   // If not set, will use the api token's user
   error = getJsonString(params, "audited_job_id", false /* optional */, &auditedJobId);
   if (!error)
      error = getJsonString(params, "user", true /* optional */, &requestUser);

   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   std::string authUser;
   if (!api::validateRequest(pConnection, requestUser, Permission::READ, AccessLevel::USER,
                             false /* impersonate */, false /* allow cookie */, &authUser))
   {
      pConnection->response().setStatusCode(http::status::Unauthorized);
      pConnection->writeResponse();
      return;
   }

   auto result = auditedJobStore().getJobById(auditedJobId);
   if (!result)
   {
      writeErrorResponse(pConnection, result.error());
      return;
   }

   boost::optional<AuditedJob> maybeAuditedJob = result.value();
   if (!maybeAuditedJob)
   {
      core::Error error = core::Error(boost::system::errc::invalid_argument,
                                      "Audited job not found: " + auditedJobId,
                                      ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   AuditedJob auditedJob = maybeAuditedJob.value();
   if (auditedJob.status == AuditedJobStatus::COMPLETED)
   {
      // If the job is completed, we get the job output from the AuditDetailsStore
      std::string rootJobPath = getDefaultJobAuditDetailsPath(auditedJob.id);
      auto result = getAuditDetails(rootJobPath);
      if (!result)
      {
         writeErrorResponse(pConnection, result.error());
         return;
      }
      
      AuditDetails auditDetails = result.value();
      json::Object outputObj;
      if (auditDetails.jobOutput.empty())
      {
         outputObj["outputType"] = "stdout";
         outputObj["output"] = "";
      }
      else
      {
         json::Value resultVal;
         error = resultVal.parse(auditDetails.jobOutput);
         if (error)
         {
            writeErrorResponse(pConnection, error);
            return;
         }
         if (!resultVal.isObject())
         {
            error = core::Error(boost::system::errc::invalid_argument,
                              "Expected object for audited job output",
                              ERROR_LOCATION);
            writeErrorResponse(pConnection, error);
            return;
         }
         outputObj = resultVal.getObject();
         if (!outputObj.hasMember("output"))
         {
            outputObj["output"] = "";
            outputObj["outputType"] = "stdout";
         }
      }

      outputObj["jobId"] = auditedJobId;
      outputObj["outputSource"] = "audit_details_store";

      json::Object resultObj;
      resultObj["audited_job_output"] = outputObj;

      json::JsonRpcResponse rpcResponse;
      rpcResponse.setResult(resultObj);
      json::setJsonRpcResponse(rpcResponse, &(pConnection->response()));

      LOG_DEBUG_MESSAGE("Sending getAuditedJobOutput response " + auditedJobId + "for: " +
                        pConnection->request().debugInfo());

      pConnection->writeResponse();
   }
   else
   {
      std::string launcherJobId = auditedJob.launcherJobId;
      // If the job is not completed, we get the output from Job Launcher
      LOG_DEBUG_MESSAGE("Sending getAuditedJobOutput request to job launcher " + auditedJobId + " for: " + 
                        pConnection->request().debugInfo());
      job_launcher::rpc::startJobOutputStreamFromApi(authUser, pConnection, launcherJobId);
   }
}

} // namespace api
} // namespace server
} // namespace rstudio
