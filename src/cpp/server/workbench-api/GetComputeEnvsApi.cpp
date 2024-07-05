/*
 * GetComputeEnvsApi.cpp
 *
 * Copyright (C) 2024 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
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

void handleGetComputeEnvsRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   std::string authUser;
   if (!api::validateRequest(ptrConnection, std::string(), Permission::READ,
                             false /* impersonate/super-admin */, false /* allow cookie */, &authUser))
   {
      ptrConnection->response().setStatusCode(http::status::Unauthorized);
      ptrConnection->writeResponse();
      return;
   }

   if (!job_launcher::launcherSessionsEnabled(false))
   {
      json::JsonRpcResponse rpcResponse;
      rpcResponse.setResult(true);
      rpcResponse.setField("version", getVersionJson());
      json::setJsonRpcResponse(rpcResponse, &(ptrConnection->response()));
      ptrConnection->writeResponse();
   }
   else
   {
      job_launcher::rpc::handleGetComputeEnvs(authUser, ptrConnection);
   }
}

} // namespace api
} // namespace server
} // namespace rstudio
