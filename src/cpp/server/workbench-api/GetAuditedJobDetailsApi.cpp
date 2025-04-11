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
#include "../ServerJobLauncherRpc.hpp"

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
                             false /* impersonate */, false /* allow cookie */, true /* require user */, &authUser))
   {
      pConnection->response().setStatusCode(http::status::Unauthorized);
      pConnection->writeResponse();
      return;
   }

   job_launcher::rpc::getAuditedJobDetailsFromApi(requestUser, auditedJobId, pConnection);
}

} // namespace api
} // namespace server
} // namespace rstudio
