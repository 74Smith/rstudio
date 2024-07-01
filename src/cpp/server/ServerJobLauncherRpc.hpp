/*
 * ServerJobLauncherRpc.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#ifndef SERVER_JOB_LAUNCHER_RPC_HPP
#define SERVER_JOB_LAUNCHER_RPC_HPP

#include <core/http/AsyncConnection.hpp>
#include <core/json/JsonRpc.hpp>

namespace rstudio {
namespace server {
namespace job_launcher {
namespace rpc {

void populateClusterCache(core::json::Array& clusters);
bool hasOnlyLocalClusterType();

std::vector<std::string> getPluginTypes();

bool validateRpcRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                        core::json::JsonRpcRequest* pOutRequest = nullptr);

core::Error initialize();

bool deleteStaleStreams();

} // namespace rpc
} // namespace launcher
} // namespace server
} // namespace rstudio

#endif // SERVER_JOB_LAUNCHER_RPC_HPP

