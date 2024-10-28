/*
 * VSCodeRpc.cpp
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
#include <server/vscode/VSCodeDb.hpp>
#include <server/vscode/VSCodeRpc.hpp>

#include <server_core/ServerDatabase.hpp>

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace vscode {
namespace {

void handleWriteStateRpcImpl(const std::string& username,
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

   std::string vscodeDbName = rpcRequest.params[0].getString();
   std::string content = rpcRequest.params[1].getString();

   LOG_DEBUG_MESSAGE("Handling VS Code write state RPC for user: " + username + " and db " +
                      vscodeDbName + " with content length " + std::to_string(content.length()) +
                      " characters.");

   int retryCount = 5;
   bool wroteState = false;   
   do {
      if (retryCount < 5)
      {
         LOG_DEBUG_MESSAGE("Retrying VS Code write state for user: " + username + " and db " +
                           vscodeDbName + " retry count: " + std::to_string(5 - retryCount));
      }
      boost::shared_ptr<database::IConnection> dbConnection;
      error = vscode::getConnection(&dbConnection, "VS Code write state");
      if (!error)
      {
         Transaction transaction(dbConnection);
         error = vscode::insertOrUpdateState(username, vscodeDbName, content, dbConnection);
         transaction.commit();
         if (!error)
         {
            LOG_DEBUG_MESSAGE("Successfully saved VS Code state for user: " + username + " and db "
                              + vscodeDbName);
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
} // anonymous namespace

void handleWriteStateRpc(const std::string& username,
                          boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   handleWriteStateRpcImpl(username, pConnection);
   pConnection->writeResponse();

   LOG_DEBUG_MESSAGE("Finished handling VS Code write state RPC for user: " + username);
}

} // namespace vscode
} // namespace server
} // namespace rstudio
