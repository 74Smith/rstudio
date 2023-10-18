/*
 * ServerDatabricksAuth.cpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <core/json/JsonRpc.hpp>

#include <server/session/ServerSessionRpc.hpp>

#include "ServerDatabricksAuth.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace databricks {

void handleListDatabricksInstances(const std::string& username,
                                   const http::Request& request,
                                   http::Response* pResponse,
                                   boost::shared_ptr<database::IConnection> connection)
{
   const std::string& body = request.body();
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse Databricks Instances RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   // TODO: For now, there are never any Databricks instances.
   json::Array instances;

   // If there are no Databricks instances available, inform the client via the
   // 'false' result.
   json::JsonRpcResponse response;
   response.setResult(!instances.isEmpty());
   if (instances.isEmpty())
   {
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   response.setField("instances", instances);
   json::setJsonRpcResponse(response, pResponse);
}

Error initialize()
{
   // For use from the Homepage, no auth cookie required.
   auto listDatabricksInstances = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleListDatabricksInstances(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   session_rpc::addHttpProxyHandler("/databricks_instances", listDatabricksInstances);

   return Success();
}

} // namespace databricks
} // namespace server
} // namespace rstudio
