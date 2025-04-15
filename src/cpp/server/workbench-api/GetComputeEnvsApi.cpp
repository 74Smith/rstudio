/*
 * GetComputeEnvsApi.cpp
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
#include "server-config.h"

#include <server/auth/api/AuthToken.hpp>
#include <server/auth/api/AuthTokenStore.hpp>

#include "../ServerJobLauncher.hpp"
#include "../ServerJobLauncherRpc.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace api {

void handleGetComputeEnvsRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   std::string authUser;
   std::string requestMethod = pConnection->request().method();
   std::string requestUser;

   // Allow either post/json rpc or simple get for this request since there are no params
   if (requestMethod != "POST" && requestMethod != "GET")
   {
      Error error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid request method: " + requestMethod, ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }
   if (requestMethod == "POST")
   {
      json::JsonRpcRequest request;

      Error error = json::parseJsonRpcRequest(pConnection->request().body(), &request);
      json::Object params = request.kwparams;
      // For impersonation, since the job launcher returns profile specific info
      if (!error)
         error = getJsonString(params, "user", true /* optional */, &requestUser);
      if (error)
         writeErrorResponse(pConnection, error);
   }
   if (!api::validateRequest(pConnection, requestUser, Permission::READ, AccessLevel::USER,
                             false /* impersonate */, true /* allow cookie */, true /* require user */, &authUser))
   {
      pConnection->response().setStatusCode(http::status::Unauthorized);
      pConnection->writeResponse();
      return;
   }

   if (!job_launcher::launcherSessionsEnabled(false))
   {
      json::JsonRpcResponse rpcResponse;
      json::Object resultObj;
      resultObj["version"] = getVersionJson();
      rpcResponse.setResult(resultObj);
      json::setJsonRpcResponse(rpcResponse, &(pConnection->response()));
      pConnection->writeResponse();
   }
   else
   {
      job_launcher::rpc::handleGetComputeEnvs(authUser, pConnection);
   }
}

} // namespace api
} // namespace server
} // namespace rstudio
