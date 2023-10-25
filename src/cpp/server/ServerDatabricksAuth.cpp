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

#include <boost/algorithm/string.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/system/Environment.hpp>

#include <server/session/ServerSessionRpc.hpp>

#include "ServerDatabricksAuth.hpp"
#include "openid_auth/TokenStore.hpp"

using namespace rstudio::core;
using namespace rstudio::server::openid_auth;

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

   // TODO: For now, there are no Databricks instances by default.
   std::vector<DatabricksInstance> instances;

   // Check for a Databricks configuration set for the server itself via the
   // standard Databricks environment variables.
   if (!system::getenv("DATABRICKS_HOST").empty())
   {
      DatabricksInstance instance = {
         system::getenv("DATABRICKS_HOST"),
         false,
         system::getenv("DATABRICKS_CLIENT_ID"),
      };
      instances.push_back(instance);
   }

   // For each instance, check if we are already authenticated by looking for a
   // corresponding OAuth2 token in the database.
   for (auto& it : instances)
   {
      const std::string issuer = it.url + "/oidc";
      std::set<std::string> scopes = it.scopes;
      if (scopes.empty())
      {
         scopes = { "all-apis", "offline_access" };
      }
      const std::string scope = boost::algorithm::join(scopes, " ");

      std::string token, refreshToken;
      boost::posix_time::ptime expiry;
      bool exists = false;
      error = oauthToken(username, issuer, scope, &token, &refreshToken, &expiry,
                         &exists, connection);
      if (error)
      {
         LOG_ERROR(error);
         it.authenticated = false;
         continue;
      }

      if (!exists)
      {
         it.authenticated = false;
         continue;
      }

      // Check for expiry.
      it.authenticated = expiry > boost::posix_time::second_clock::universal_time();
   }

   // If there are no Databricks instances available, inform the client via the
   // 'false' result.
   json::JsonRpcResponse response;
   response.setResult(!instances.empty());
   if (instances.empty())
   {
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   json::Array instancesArray;
   for (const auto& it : instances)
   {
      instancesArray.push_back(it.toJson());
   }

   response.setField("instances", instancesArray);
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
