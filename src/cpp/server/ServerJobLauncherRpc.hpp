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
#include <core/r_util/RSessionContext.hpp>

namespace rstudio {
namespace server {
namespace job_launcher {
namespace rpc {

void populateClusterCache(core::json::Array& clusters);
bool hasOnlyLocalClusterType();

std::vector<std::string> getPluginTypes();

bool isLocalClusterName(const std::string& clusterName);
bool isLocalClusterType(const std::string& clusterType);
bool isKubernetesClusterType(const std::string& clusterType);
bool isKubernetesClusterName(const std::string& clusterName);

bool validateRpcRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                        core::json::JsonRpcRequest* pOutRequest = nullptr);

void handleGetComputeEnvs(const std::string& username, boost::shared_ptr<core::http::AsyncConnection> pConnection);

core::Error initialize();

bool deleteStaleStreams();
typedef boost::function<void(const std::string& username,
                             boost::shared_ptr<core::http::AsyncConnection> pConnection,
                             bool launched,
                             const core::Error& error)> LaunchSessionResponseHandler;

void sendLaunchSession(const std::string& username,
                       boost::shared_ptr<core::http::AsyncConnection> pConnection,
                       const core::r_util::SessionContext& context,
                       const core::json::JsonRpcRequest& jsonRequest,                  
                       LaunchSessionResponseHandler responseHandler,
                       const core::json::Array& startHooks = core::json::Array(),
                       const core::json::Array& endHooks = core::json::Array(),
                       const core::json::Array& environment = core::json::Array(),
                       const std::string& openFile = "");

void submitJobFromApi(const std::string& username,
                      boost::shared_ptr<core::http::AsyncConnection> pConnection,
                      const core::json::Object& job,
                      bool applyConfigSettings,
                      bool isAudited);

void submitInspectionJob(const std::string& username,
                         boost::shared_ptr<core::http::AsyncConnection> pConnection,
                         const core::json::Object& job,
                         const std::string clusterName,
                         const boost::optional<std::string>& resourceId);

void stopJobFromApi(const std::string& username,
                    const std::string& jobId,
                    const std::string& operation,
                    boost::shared_ptr<core::http::AsyncConnection> pConnection);

void getAuditedJobDetailsFromApi(const std::string& username,
                                 const std::string& auditedJobId,
                                 boost::shared_ptr<core::http::AsyncConnection> pConnection);

void startJobOutputStreamFromApi(const std::string& username,
                                 boost::shared_ptr<core::http::AsyncConnection> pConnection,
                                 std::string jobId);

void markSessionAsShuttingDown(const std::string& sessionId, const std::string& username);

} // namespace rpc
} // namespace launcher
} // namespace server
} // namespace rstudio

#endif // SERVER_JOB_LAUNCHER_RPC_HPP

