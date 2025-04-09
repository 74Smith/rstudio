/*
 * AuditedJobsRpc.cpp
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

#include "AuditedJobsRpc.hpp"

#include <core/json/JsonRpc.hpp>

#include <server/auth/ServerAuthHandler.hpp>

#include "AuditedJob.hpp"
#include "AuditedJobStore.hpp"
#include "JobJsonBuilder.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace audited_jobs {

namespace {

static const int kGetJobsMaxLimit = 100;
static const int kGetJobsDefaultLimit = 10;
static const int kGetJobsDefaultOffset = 0;

struct GetCompletedAuditedJobsParams
{
   int offset = kGetJobsDefaultOffset;
   int limit = kGetJobsDefaultLimit;
};

Result<GetCompletedAuditedJobsParams> parseGetCompletedAuditedJobsParams(const json::Array& params)
{
   GetCompletedAuditedJobsParams parsedParams;

   if (params.getSize() == 0)
      return parsedParams;

   json::Value requestValue = params.getValueAt(0);

   if (!requestValue.isObject())
      return Unexpected(Error(json::errc::ParseError,
                               "Invalid parameters for get_completed_audited_jobs",
                               ERROR_LOCATION));

   json::Object requestObj = requestValue.getObject();

   if (requestObj.hasMember("offset"))
   {
      if (!requestObj["offset"].isInt())
         return Unexpected(Error(json::errc::ParamInvalid,
                                  "Invalid offset parameter for get_completed_audited_jobs request,"
                                  " must be an integer.",
                                  ERROR_LOCATION));
      parsedParams.offset = requestObj["offset"].getInt();
   }

   if (requestObj.hasMember("limit"))
   {
      if (!requestObj["limit"].isInt())
         return Unexpected(Error(json::errc::ParamInvalid,
                                  "Invalid limit parameter for get_completed_audited_jobs request, "
                                  "must be an integer.",
                                  ERROR_LOCATION));
      parsedParams.limit = requestObj["limit"].getInt();
   }

   return parsedParams;
}

Error validateRequestOffsetLimit(int offset, int limit)
{
   if (offset < 0)
      return Error(json::errc::ParamInvalid,
                   "Invalid offset parameter for get_completed_audited_jobs request "
                   "( " + std::to_string(offset) + "), "
                   "must be a non-negative integer.",
                   ERROR_LOCATION);

   if (limit <= 0)
      return Error(json::errc::ParamInvalid,
                   "Invalid limit parameter for get_completed_audited_jobs request "
                   "( " + std::to_string(limit) + "), "
                   "must be a positive integer.",
                   ERROR_LOCATION);

   if (limit > kGetJobsMaxLimit)
      return Error(json::errc::ParamInvalid,
                   "Invalid limit parameter for get_completed_audited_jobs request "
                   "( " + std::to_string(limit) + "), "
                   "must be less than or equal to " + std::to_string(kGetJobsMaxLimit) + ".",
                   ERROR_LOCATION);

   return Success();
}

void writeErrorResponse(
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    const Error& error)
{
   LOG_ERROR(error);
   json::setJsonRpcError(error, &(pConnection->response()), true);
   pConnection->writeResponse();
}

} // anonymous namespace

void getCompletedAuditedJobsHandler(const std::string& username,
                                    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   LOG_DEBUG_MESSAGE("Handling list audited jobs RPC request for user: " + username);

   json::JsonRpcRequest rpcRequest;
   const std::string& body = pConnection->request().body();
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse audited jobs RPC request: " + body);
      writeErrorResponse(pConnection, error);
      return;
   }

   const auto paramsResult = parseGetCompletedAuditedJobsParams(rpcRequest.params);
   if (!paramsResult)
   {
      error = paramsResult.error();
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse parameters from audited jobs RPC request: " + body);
      writeErrorResponse(pConnection, error);
      return;
   }

   const auto params = paramsResult.value();
   error = validateRequestOffsetLimit(params.offset, params.limit);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Invalid parameter for get_completed_audited_jobs request: " + body);
      writeErrorResponse(pConnection, error);
      return;
   }

   auto idResult = auth::handler::getUserId(username);
   if (!idResult)
   {
      error = Error(json::errc::ExecutionError,
                    "Failed to get audited jobs for user " + username + ", error getting user id",
                    idResult.error(),
                    ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   LOG_DEBUG_MESSAGE("Getting audited jobs for user: " + username);

   auto userId = idResult.value();
   auto listJobsResult = auditedJobStore().listUsersJobsPaginated(userId,
                                                                  params.offset,
                                                                  params.limit);
   if (!listJobsResult)
   {
      error = Error(json::errc::ExecutionError,
                    "Failed to get audited jobs for user " + username + " from audited jobs store",
                    listJobsResult.error(),
                    ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   json::JsonRpcResponse response;
   std::vector<AuditedJob> jobs = listJobsResult.value();
   if (jobs.empty())
   {
      response.setResult(false);
      json::setJsonRpcResponse(response, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   json::Array auditedJobsArray;
   for (const auto& job : jobs)
   {
      if (job.status == AuditedJobStatus::COMPLETED)
      {
         if (!job.launcherData)
         {
            LOG_ERROR(Error(json::errc::ExecutionError,
                            "Audited job " + job.id + " has no launcher data",
                            ERROR_LOCATION));
            continue;
         }

         JobJsonBuilderInput jobJsonBuilderInput(job);
         auto jobJsonResult = jobToJson(jobJsonBuilderInput);
         if (!jobJsonResult)
         {
            LOG_ERROR(Error(json::errc::ParseError,
                            "Failed to convert audited job " + job.id + " to JSON",
                            jobJsonResult.error(),
                            ERROR_LOCATION));
            continue;
         }

         json::Object jobObj = jobJsonResult.value();
         auditedJobsArray.push_back(jobObj);
      }
   }

   if (auditedJobsArray.isEmpty())
   {
      response.setResult(false);
      json::setJsonRpcResponse(response, &(pConnection->response()));
      pConnection->writeResponse();
      return;
   }

   LOG_DEBUG_MESSAGE("Returning completed audited jobs for user: " + username);

   response.setResult(true);
   response.setField("audited_jobs", auditedJobsArray);
   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
