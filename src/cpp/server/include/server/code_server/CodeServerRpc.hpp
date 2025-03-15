/*
 * CodeServerRpc.hpp
 *
 * Copyright (C) 2024 by RStudio, PBC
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

#ifndef SERVER_CODE_SERVER_RPC_HPP
#define SERVER_CODE_SERVER_RPC_HPP

#include <core/http/AsyncConnection.hpp>
#include <server/code_server/CodeServerProduct.hpp>

namespace rstudio {
namespace server {
namespace code_server {

constexpr const char * kWriteSessionState = "/storage/session_state";
constexpr const char * kHeartbeat = "/heartbeat";
constexpr const char * kGetLastSeen = "/get_last_seen";

void handleHeartbeatRpc(const std::string& username,
                        boost::shared_ptr<core::http::AsyncConnection> pConnection);
void handleGetHeartbeatRpc(const std::string& username,
                        boost::shared_ptr<core::http::AsyncConnection> pConnection);

void handleWriteStateRpc(const std::string& username,
                         boost::shared_ptr<core::http::AsyncConnection> pConnection);

core::Error recordHeartbeatForSession(const std::string& sessionId,
                                const std::string& username,
                                code_server::Product product);

} // namespace code_server
} // namespace server
} // namespace rstudio

#endif // SERVER_CODE_SERVER_RPC_HPP
