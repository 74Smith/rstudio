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
   const http::Response& response)
{
   // forward response to client
   pConnection->writeResponse(response);
}

} // anonymous namespace

void proxySpawnerRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   const core::http::Request& request = pConnection->request();
   json::Value params;

   // attempt to extract parameters from the request; if we're succesful, use them; it's normal for
   // this to fail when e.g. the request body is empty, in which case we'll pass an empty set of
   // parameters.
   if (!json::parse(request.body(), &params)) {
      params = json::Array();
   }
   
   server_core::sessions::sendMethodToLocalServer(
            pConnection,
            "spawner_rpc" + http::util::pathAfterPrefix(request, kWorkspacesSpawnerRpc),
            params,
            options().rpcSharedSecret(),
            boost::bind(handleSpawnerRpcResponse, pConnection, _1),
            boost::bind(handleSpawnerRpcError, pConnection, _1));
}

} // namespace workspaces
} // namespace session
} // namespace rstudio

