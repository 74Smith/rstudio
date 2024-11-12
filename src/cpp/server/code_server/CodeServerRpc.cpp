/*
 * CodeServerRpc.cpp
 *
 * Copyright (C) 2024 by Posit Software, PBC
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

#include <boost/date_time/posix_time/posix_time.hpp>

#include <core/json/JsonRpc.hpp>

#include <server/ServerOptions.hpp>
#include <server/code_server/CodeServerRpc.hpp>
#include <server/code_server/CodeServerDb.hpp>

#include <server_core/ServerDatabase.hpp>

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace code_server {
namespace {

void handleHearbeatRpcImpl(const std::string& username,
                        boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(pConnection->request().body(), &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", pConnection->request().body());
      error.addOrUpdateProperty("description", "Failed to parse VSCode State RPC request: " + pConnection->request().body());
      json::setJsonRpcError(error, &pConnection->response(), true);
      LOG_ERROR(error);
      return;
   }

   json::Object args = rpcRequest.kwparams;
   std::string sessionId, rpcUsername, productString;
   json::readObject(args, 
                    "sessionId", sessionId,
                    "username", rpcUsername,
                    "product", productString);

   Product product = productFromString(productString);

   LOG_DEBUG_MESSAGE("Handling " + productName(product) + " RPC for user: " + username + "/" + rpcUsername + " and ID " + sessionId);

   boost::posix_time::ptime now = boost::posix_time::second_clock::universal_time();
   
   boost::shared_ptr<database::IConnection> dbConnection;
   error = code_server::getConnection(&dbConnection, productName(product) + " write user_last_seen", product);
   bool wroteState = false;
   if (!error)
   {
      Transaction transaction(dbConnection);
      error = code_server::insertOrUpdateLastTimeSeen(username, sessionId, now, dbConnection, product);
      transaction.commit();
      if (!error)
      {
         wroteState = true;
      }
   }
   if (!wroteState)
   {
      pConnection->response().setError(http::status::InternalServerError, error.getMessage());
      LOG_ERROR(error);
   }

   json::JsonRpcResponse response;
   response.result() = "OK";
   json::Object result;

   response.setResult(result);
   json::setJsonRpcResponse(response, &pConnection->response());
}
} // anonymous namespace

void handleHeartbeatRpc(const std::string& username,
                        boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   handleHearbeatRpcImpl(username, pConnection);
   pConnection->writeResponse();
}

} // namespace code_server
} // namespace server
} // namespace rstudio
