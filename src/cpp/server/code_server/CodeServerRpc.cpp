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

bool validateRpcAuth(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                             const std::string& username,
                             const std::string& requestUsername)
{
   // ensure that the request username is the same as the actual username
   // otherwise, ensure that the real user is trusted to be able to send RPC messages
   // to the target session (via presence of rpc secret key)
   if (username != requestUsername)
   {
      if (!pConnection->request().containsHeader(kServerRpcSecretHeader))
      {
         LOG_WARNING_MESSAGE("Code Server RPC " + pConnection->request().uri() +
                             " received on behalf of a different user, "
                             "but lacked permission. Actual user: " + username +
                             ", request user: " + requestUsername);

         pConnection->response().setError(http::status::Unauthorized, "User mismatch");
         return false;
      }
   }

   return true;
}

void handleHeartbeatRpcImpl(const std::string& username,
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

   // Error for pConnection set inside function on error, so just return on fail
   if (!validateRpcAuth(pConnection, username, rpcUsername))
      return;

   Product product = productFromString(productString);

   LOG_DEBUG_MESSAGE("Handling " + productName(product) + " RPC for user: " + username + "/" + rpcUsername + " and ID " + sessionId);

   if (recordHeartbeatForSession(sessionId, username, product) != Success())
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

void handleWriteStateRpcImpl(const std::string& username,
                             boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(pConnection->request().body(), &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", pConnection->request().body());
      error.addOrUpdateProperty("description", "Failed to parse Session State RPC request: " + pConnection->request().body());
      json::setJsonRpcError(error, &pConnection->response(), true);
      LOG_ERROR(error);
      return;
   }

   std::string productId = rpcRequest.params[0].getString();
   std::string dbName = rpcRequest.params[1].getString();
   std::string content = rpcRequest.params[2].getString();

   Product product = productFromString(productId);
   if (product == Product::UNKNOWN)
   {
      error.addProperty("user", username);
      error.addProperty("body", pConnection->request().body());
      error.addOrUpdateProperty("description", "Unknown product: " + productId);
      json::setJsonRpcError(error, &pConnection->response(), true);
      LOG_ERROR(error);
      return;
   }
   LOG_DEBUG_MESSAGE("Handling " + productName(product) + "write state RPC for user: " + username +
                     " and db " + dbName + " with content length " +
                     std::to_string(content.length()) + " characters.");

   int retryCount = 5;
   bool wroteState = false;   
   do {
      if (retryCount < 5)
      {
         LOG_DEBUG_MESSAGE("Retrying " + productName(product) + " write state for user: " + username + " and db " +
                           dbName + " retry count: " + std::to_string(5 - retryCount));
      }
      boost::shared_ptr<database::IConnection> dbConnection;
      error = getConnection(&dbConnection, productName(product) + " write_session_state", product);
      if (!error)
      {
         Transaction transaction(dbConnection);
         error = insertOrUpdateState(username, dbName, content, dbConnection, product);
         transaction.commit();
         if (!error)
         {
            LOG_DEBUG_MESSAGE("Successfully saved " + productName(product) + " state for user: " + username + " and db "
                              + dbName);
            wroteState = true;
            break;
         }
      }
   } while (--retryCount > 0);
   if (!wroteState)
   {
      pConnection->response().setError(http::status::InternalServerError, error.getMessage());
      LOG_ERROR(error);
   }
}

void handleGetHeartbeatRpcImpl(const std::string& username,
                          boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(pConnection->request().body(), &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", pConnection->request().body());
      error.addOrUpdateProperty("description", "Failed to parse get_heartbeat RPC request: " + pConnection->request().body());
      json::setJsonRpcError(error, &pConnection->response(), true);
      LOG_ERROR(error);
      return;
   }

   json::JsonRpcResponse response;
   json::Object args = rpcRequest.kwparams;
   json::Array sessionIds;
   std::string rpcUsername;
   json::readObject(args,
                    "sessionIds", sessionIds,
                    "username", rpcUsername);

   // Error for pConnection set inside function on error, so just return on fail
   if (!validateRpcAuth(pConnection, username, rpcUsername))
      return;

   boost::shared_ptr<database::IConnection> dbConnection;
   error = code_server::getConnection(&dbConnection, "get_heartbeat for session IDs", code_server::VSCode);
   if (error) {
      pConnection->response().setError(http::status::InternalServerError, error.getMessage());
      LOG_ERROR(error);
      return;
   }

   // Empty session IDs means we're requesting all sessions for the given username
   json::Array timeouts;
   if (sessionIds.isEmpty())
   {
      error = code_server::getLastTimesSeenForUsername(timeouts, rpcUsername, dbConnection, true);
      if (error) {
         pConnection->response().setError(http::status::InternalServerError, error.getMessage());
         LOG_ERROR(error);
         return;
      }
      LOG_DEBUG_MESSAGE("Heartbeat success for user with timeouts: " + timeouts.writeFormatted() + " for: " + pConnection->request().debugInfoFinal());
   }
   // Otherwise, only return the ones requested
   else {
      std::string idsStr = "";
      for (const auto& id : sessionIds)
      {
         if (json::isType<std::string>(id))
            idsStr.append("'" + id.getString() + "',");
      }
      idsStr.pop_back(); // remove the trailing comma


      error = code_server::getLastTimesSeenForSessionIds(timeouts, idsStr, username, dbConnection, true);
      if (error) {
         pConnection->response().setError(http::status::InternalServerError, error.getMessage());
         LOG_ERROR(error);
         return;
      }
      LOG_DEBUG_MESSAGE("Heartbeat success for session ids: " + idsStr + " with timeouts: " + timeouts.writeFormatted() + " for: " + pConnection->request().debugInfoFinal());
   }

   response.setField("success", true);
   response.setField("timeouts", timeouts);


   json::setJsonRpcResponse(response, &pConnection->response());
}
} // anonymous namespace

void handleHeartbeatRpc(const std::string& username,
                        boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   handleHeartbeatRpcImpl(username, pConnection);
   pConnection->writeResponse();
}

void handleGetHeartbeatRpc(const std::string& username,
                        boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   handleGetHeartbeatRpcImpl(username, pConnection);
   pConnection->writeResponse();
}

void handleWriteStateRpc(const std::string& username,
                          boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   handleWriteStateRpcImpl(username, pConnection);
   pConnection->writeResponse();
   LOG_DEBUG_MESSAGE("Finished handling write state RPC for user: " + username);
}

Error recordHeartbeatForSession(const std::string& sessionId,
                                const std::string& username,
                                code_server::Product product)
{
   boost::posix_time::ptime now = boost::posix_time::second_clock::universal_time();
   
   boost::shared_ptr<database::IConnection> dbConnection;
   Error error = code_server::getConnection(&dbConnection, productName(product) + " write user_last_seen", product);
   if (!error)
   {
      error = code_server::insertOrUpdateLastTimeSeen(username, sessionId, now, dbConnection, product);
   }

   return error;
}

} // namespace code_server
} // namespace server
} // namespace rstudio
