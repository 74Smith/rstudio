/*
 * StopJobApi.cpp
 *
 * Copyright (C) 2024 by Posit, PBC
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

#include <server/auth/api/AuthToken.hpp>
#include <server/auth/api/AuthTokenStore.hpp>

#include <session/SessionWorkspaces.hpp>
#include <core/r_util/RSessionContext.hpp>

#include "../ServerJobLauncher.hpp"
#include "../ServerJobLauncherRpc.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace api {

void handleStopJobRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }
   if (pConnection->request().method() != "POST" || request.method != kMethodStopJob)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid request method: " + pConnection->request().method() +
                  " " + request.method, ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   json::Object params = request.kwparams;
   std::string jobId;
   bool forceQuit;
   std::string requestUser;

   // If not set, will use the api token's user
   error = getJsonString(params, "job_id", false /* optional */, &jobId);
   if (!error)
      error = json::getOptionalParam(params, "force_quit", false, &forceQuit);
   if (!error)
      error = getJsonString(params, "user", true /* optional */, &requestUser);

   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   std::string authUser;
   // requires a user api token for the request user or admin privs to stop any session
   if (!api::validateRequest(pConnection, requestUser, Permission::WRITE, AccessLevel::USER,
                             false /* impersonate */, false /* allow cookie */, true /* require user */, &authUser))
   {
      pConnection->response().setStatusCode(http::status::Unauthorized);
      pConnection->writeResponse();
      return;
   }

   std::string operation = forceQuit ? "kill" : "stop";

   LOG_DEBUG_MESSAGE("Sending api request to job launcher " + operation + " " + jobId + " for: " + pConnection->request().debugInfo());

   job_launcher::rpc::stopJobFromApi(authUser, jobId, operation, pConnection);
}

} // namespace api
} // namespace server
} // namespace rstudio
