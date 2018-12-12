/*
 * WorkspacesLauncherProxy.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <core/Error.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/Util.hpp>

#include <core/json/Json.hpp>
#include <core/json/JsonRpc.hpp>

#include <session/SessionWorkspaces.hpp>

#include <server_core/SocketRpc.hpp>
#include <server_core/http/ConnectionContext.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

#include "WorkspacesLauncherProxy.hpp"
#include "WorkspacesOptions.hpp"

namespace rstudio {
namespace session {
namespace workspaces {

using namespace rstudio::core;
using namespace rstudio::server_core;

namespace {

void handleLauncherRpcError(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   const Error& error)
{
   // forward error to client
   pConnection->response().setError(error);
   pConnection->writeResponse();
}


void handleLauncherRpcResponse(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   const core::http::Response& response)
{
   // forward response to client
   pConnection->writeResponse(response);
}

bool handleLauncherRpcStream(
   boost::shared_ptr<server_core::http::ConnectionContext> pContext,
   boost::shared_ptr<std::atomic_bool> pConnectionClosed,
   const core::http::Response& response,
   const std::string& content)
{
   // stop streaming if the client connection is closed
   if (*pConnectionClosed)
      return false;

   // all the job launcher endpoints return JSON, so don't bother to parse (just pass the text through as
   // JSON)
   pContext->writeStreamResponse(content, core::http::status::Ok, "application/json");
   return true;
}

} // anonymous namespace

void proxyLauncherRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   const core::http::Request& request = pConnection->request();
   json::Value params;

   // attempt to extract parameters from the request; if we're successful, use them; it's normal for
   // this to fail when e.g. the request body is empty, in which case we'll pass an empty set of
   // parameters.
   if (!json::parse(request.body(), &params))
   {
      params = json::Array();
   }

   std::string method = core::http::util::pathAfterPrefix(request, kWorkspacesLauncherRpc);

   // create a connection context for any streaming content
   boost::shared_ptr<server_core::http::ConnectionContext> pContext;

   // keep track of the connection state so we can cancel any streams if the client closes its connection
   boost::shared_ptr<std::atomic_bool> pConnectionClosed = boost::make_shared<std::atomic_bool>(false);

   bool streaming = boost::algorithm::ends_with(request.uri(), "stream");
   if (streaming)
   {
      pContext = boost::make_shared<server_core::http::ConnectionContext>(pConnection);
      pContext->setConnectionClosedCallback([=](){pConnectionClosed->store(true);});
   }

   server_core::sessions::sendMethodToLocalServer(
            pConnection->ioService(),
            "job_launcher_rpc" + method,
            params,
            options().rpcSharedSecret(),
            boost::bind(handleLauncherRpcResponse, pConnection, _1),
            boost::bind(handleLauncherRpcError, pConnection, _1),
            streaming ? 
               boost::bind(handleLauncherRpcStream, pContext, pConnectionClosed, _1, _2) :
               core::http::ChunkHandler());
}

} // namespace workspaces
} // namespace session
} // namespace rstudio

