/*
 * WorkspacesSpawnerProxy.cpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#include "WorkspacesSpawnerProxy.hpp"
#include "WorkspacesOptions.hpp"

namespace rstudio {
namespace session {
namespace workspaces {

using namespace rstudio::core;
using namespace rstudio::server_core;

namespace {

void handleSpawnerRpcError(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   const Error& error)
{
   // forward error to client
   pConnection->response().setError(error);
   pConnection->writeResponse();
}


void handleSpawnerRpcResponse(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   const core::http::Response& response)
{
   // forward response to client
   pConnection->writeResponse(response);
}

void handleSpawnerRpcStream(
   boost::shared_ptr<server_core::http::ConnectionContext> pContext,
   const core::http::Response& response,
   const std::string& content)
{
   // all the spawner endpoints return JSON, so don't bother to parse (just pass the text through as
   // JSON)
   pContext->writeStreamResponse(content, core::http::status::Ok, "application/json");
}

} // anonymous namespace

void proxySpawnerRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   const core::http::Request& request = pConnection->request();
   json::Value params;

   // attempt to extract parameters from the request; if we're succesful, use them; it's normal for
   // this to fail when e.g. the request body is empty, in which case we'll pass an empty set of
   // parameters.
   if (!json::parse(request.body(), &params))
   {
      params = json::Array();
   }

   std::string method = core::http::util::pathAfterPrefix(request, kWorkspacesSpawnerRpc);

   // if this is a streaming method, create a connection context
   boost::shared_ptr<server_core::http::ConnectionContext> pContext;
   bool streaming = boost::algorithm::ends_with(request.uri(), "stream");
   if (streaming)
   {
      std::atomic<unsigned int> id(0);
      pContext = boost::make_shared<server_core::http::ConnectionContext>(
            pConnection, "proxy", 0, id);
   }

   server_core::sessions::sendMethodToLocalServer(
            pConnection,
            "spawner_rpc" + method,
            params,
            options().rpcSharedSecret(),
            boost::bind(handleSpawnerRpcResponse, pConnection, _1),
            boost::bind(handleSpawnerRpcError, pConnection, _1),
            streaming ? 
               boost::bind(handleSpawnerRpcStream, pContext, _1, _2) :
               core::http::ChunkHandler());
}

} // namespace workspaces
} // namespace session
} // namespace rstudio

