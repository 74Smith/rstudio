/*
 * GetUsersApi.cpp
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

#include <server/auth/api/AuthToken.hpp>
#include <server/auth/api/AuthTokenStore.hpp>
#include <server/auth/ServerAuthHandler.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace api {

void handleGetUsersRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   std::string authUser;
   std::string requestMethod = pConnection->request().method();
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
      if (error || request.method != kMethodGetUsers)
         writeErrorResponse(pConnection, error);
   }

   // Requires admin level read-only permissions
   if (!api::validateRequest(pConnection, std::string(), Permission::READ, AccessLevel::ADMIN,
                             false /* impersonate */, false /* allow cookie */, false /* require user */, &authUser))
   {
      pConnection->response().setStatusCode(http::status::Unauthorized);
      pConnection->writeResponse();
      return;
   }

   json::JsonRpcResponse rpcResponse;
   json::Array users = auth::handler::getAllUsers();
   rpcResponse.setResult(users);
   json::setJsonRpcResponse(rpcResponse, &(pConnection->response()));
   pConnection->writeResponse();
}

} // namespace api
} // namespace server
} // namespace rstudio
