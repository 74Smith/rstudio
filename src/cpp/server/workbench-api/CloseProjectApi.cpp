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

#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/r_util/RSessionContext.hpp>

#include <server/DBActiveSessionStorage.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPaths.hpp>

#include <session/SessionWorkspaces.hpp>

using namespace rstudio::core;
using rstudio::core::r_util::ProjectId;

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
   bool invalid = false;
   if (params.hasMember("username"))
   {
      json::Value userVal = params["username"];
      if (userVal.isString())
         username = userVal.getString();
      else
         invalid = true;
   }

   ProjectId projectId;
   if (!params.hasMember("project_id"))
   {
     invalid = true;
   }
   else
   {
      json::Value projectIdVal = params["project_id"];
      if (projectIdVal.isString())
         projectId = ProjectId(projectIdVal.getString());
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

   // TODO: use this once project metadata is in the database
   // error = storage::closeProjectById(username, projectId);


   // FIXME: temporary implementation cribbed from ServerMultiSession

   // we need to call the rworkspaces executable to sort this out
   // (since it will be able to read from the user's shared storage).
   // however, we don't know exactly where in the cluster the rworkspaces
   // executable is (or even if it's in the cluster) so we need to
   // go in through the front http door and allow the system to route to
   // (and if necessary create) the rworkspaces process

   // create blocking client for the main server url
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
      new http::LocalStreamAsyncClient(ptrConnection->ioContext(), serverLocalSocketPath()));

   // build URI
   r_util::SessionScope scope = session::workspaces::workspacesSessionScope();
   std::string uri = r_util::urlPathForSessionScope(scope);
   uri.pop_back(); // remove the trailing /
   uri += std::string(kWorkspacesHomeCloseProject) + "?projectId=" + projectId.id();

   // build request
   http::Request projRequest;
   projRequest.setMethod("GET");
   projRequest.setUri(uri);
   bool sslEnabled = getServerBoolOption(kSslEnabled);
   std::string wwwPort = options().wwwPort(sslEnabled);

   // As this is a loopback request to locahost, it needs to set the Host, and X-Forwarded-* headers like a regular proxy server.
   static const std::string headerNames[] = { "Host", "X-Forwarded-Proto", "X-Forwarded-Host", "X-Forwarded-Port", "Forwarded", "X-RStudio-Request"};

   for (const std::string& headerName : headerNames)
   {
      const std::string& headerVal = ptrConnection->request().headerValue(headerName);
      if (!headerVal.empty())
         projRequest.setHeader(headerName, headerVal);
   }

   projRequest.setHeader("Accept", "*/*");
   projRequest.setHeader("Connection", "close");
   projRequest.setHeader("Cookie", ptrConnection->request().headerValue("cookie"));
   std::string userHeader = getServerStringOption(kAuthProxyUserHeader);
   std::string proxiedUser = ptrConnection->request().headerValue(userHeader);
   if (!proxiedUser.empty())
      projRequest.setHeader(userHeader, proxiedUser);

   LOG_DEBUG_MESSAGE("- Request to workspaces to close project: " + uri + (proxiedUser.empty() ? "" : " proxied user: " + proxiedUser));

   // execute
   pClient->request().assign(projRequest);
   pClient->execute(
      [ptrConnection](const http::Response&)
      {
         LOG_DEBUG_MESSAGE("Successfully closed project via rworkspaces");
         ptrConnection->response().setStatusCode(http::status::Ok);
         ptrConnection->writeResponse();
      },
      [ptrConnection](const core::Error& error)
      {
         LOG_ERROR_MESSAGE("Error closing project via rworkspaces");
         LOG_ERROR(error);
         writeErrorResponse(ptrConnection, error);
      }
   );
}

} // namespace api
} // namespace server
} // namespace rstudio
