/*
 * CloseProjectApi.cpp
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

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <server/DBActiveSessionStorage.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace api {

void handleCloseProjectRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(ptrConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }

   if (ptrConnection->request().method() != "POST" || request.method != kMethodCloseProject)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid request method: " + ptrConnection->request().method() +
                  " " + request.method, ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }

   json::Object params = request.kwparams;

   std::string username; // defaults to API user
   bool invalid;
   if (params.hasMember("username"))
   {
      json::Value userVal = params["username"];
      if (userVal.isString())
         username = userVal.getString();
      else
         invalid = true;
   }

   std::string projectId;
   if (!params.hasMember("project_id"))
   {
     invalid = true;
   }
   else
   {
      json::Value projectIdVal = params["project_id"];
      if (projectIdVal.isString())
         projectId = projectIdVal.getString();
      else
         invalid = true;
   }

   if (invalid)
   {
     error = core::Error(boost::system::errc::invalid_argument,
         "Invalid parameters to request - expecting required username and project_id",
         ERROR_LOCATION);
     writeErrorResponse(ptrConnection, error);
     return;
   }

   std::string authUser;
   if (!api::validateRequest(ptrConnection, username, Permission::WRITE, AccessLevel::USER,
                             false /* impersonate */, true /* allow cookie */, true /* require user */, &authUser))
   {
      ptrConnection->response().setStatusCode(http::status::Unauthorized);
      ptrConnection->writeResponse();
      return;
   }
   username = authUser;

   error = storage::closeProjectById(username, projectId);

   if (error)
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }

   ptrConnection->response().setStatusCode(http::status::Ok);
   ptrConnection->writeResponse();
}

} // namespace api
} // namespace server
} // namespace rstudio
