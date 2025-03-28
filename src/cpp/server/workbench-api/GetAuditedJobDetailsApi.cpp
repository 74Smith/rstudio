/*
 * GetAuditedJobDetailsApi.cpp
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

#include <server/ServerOptionsOverlay.hpp>

#include "../audited_jobs/AuditDetailsStore.hpp"
#include "../audited_jobs/AuditedJob.hpp"
#include "../audited_jobs/AuditedJobStore.hpp"

using namespace rstudio::server::audited_jobs;

namespace rstudio {
namespace server {
namespace api {

void handleGetAuditedJobDetailsRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection)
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

   if (pConnection->request().method() != "POST" || request.method != kMethodGetAuditedJobDetails)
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
      error = core::Error(boost::system::errc::invalid_argument,
                          "Audited job not found: " + auditedJobId,
                          ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   AuditedJob auditedJob = maybeAuditedJob.value();
   if (auditedJob.status != AuditedJobStatus::COMPLETED)
   {
      // audit details can only be retrieved for completed jobs
      error = core::Error(boost::system::errc::invalid_argument,
                          "Audited job is not completed: " + auditedJobId,
                          ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   std::string rootJobPath = getDefaultJobAuditDetailsPath(auditedJob.id);
   auto detailsResult = getAuditDetails(rootJobPath);
   if (!detailsResult)
   {
      writeErrorResponse(pConnection, detailsResult.error());
      return;
   }
   
   AuditDetails auditDetails = detailsResult.value();
   std::string signature  = auditDetails.signature.empty() ? "" : auditDetails.signature;
   std::string summary = auditDetails.environmentSummary.empty() ? "" : auditDetails.environmentSummary;
   std::string userDefinedData = auditDetails.userDefinedData.empty() ? "" : auditDetails.userDefinedData;
   
   json::Object scriptOutputObj;
   if (!signature.empty())
   {
      scriptOutputObj["signature"] = signature;
   }
   if (!userDefinedData.empty())
   {
      json::Value userDefinedDataVal;
      error = userDefinedDataVal.parse(userDefinedData);
      if (error)
      {
         error.addProperty("description", "Failed to parse user defined data");
         writeErrorResponse(pConnection, error);
         return;
      }
      if (!userDefinedDataVal.isArray())
      {
         error = core::Error(boost::system::errc::invalid_argument,
                             "Expected array for user defined data",
                             ERROR_LOCATION);
         writeErrorResponse(pConnection, error);
         return;
      }
      json::Array userDefinedDataArr = userDefinedDataVal.getArray();
      scriptOutputObj["user_defined_data"] = userDefinedDataArr;
   }

   json::Object environmentObj;
   if (!summary.empty())
   {
      json::Object summaryObj;
      json::Value summaryVal;
      error = summaryVal.parse(summary);
      if (error)
      {
         error.addProperty("description", "Failed to parse environment summary");
         writeErrorResponse(pConnection, error);
         return;
      }
      if (!summaryVal.isObject())
      {
         error = core::Error(boost::system::errc::invalid_argument,
                             "Expected object for environment summary",
                             ERROR_LOCATION);
         writeErrorResponse(pConnection, error);
         return;
      }
      summaryObj = summaryVal.getObject();
      environmentObj["summary"] = summaryObj;
   }

   json::Object detailsObj;
   detailsObj["script_output"] = scriptOutputObj;  
   detailsObj["environment"] = environmentObj;

   json::Object resultObj;
   resultObj["audit_details"] = detailsObj;

   json::JsonRpcResponse rpcResponse;
   rpcResponse.setResult(resultObj);
   json::setJsonRpcResponse(rpcResponse, &(pConnection->response()));

   LOG_DEBUG_MESSAGE("Sending getAuditedJobDetails response " + auditedJobId + " for " +
                     pConnection->request().debugInfo());

   pConnection->writeResponse();
}

} // namespace api
} // namespace server
} // namespace rstudio
