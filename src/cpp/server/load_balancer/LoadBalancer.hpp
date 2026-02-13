/*
 * LoadBalancer.hpp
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

#ifndef SERVER_LOAD_BALANCER_HPP
#define SERVER_LOAD_BALANCER_HPP

#include <set>
#include <string>
#include <vector>

#include <server/load_balancer/Node.hpp>

#include <core/http/AsyncClient.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/r_util/RSessionContext.hpp>

#include <shared_core/json/Json.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace load_balancer {

const int kProxyRejectStatusCode = 205;

std::set<std::string> ipAddresses();
std::vector<Node> nodes();
bool isLoadBalanced();
bool reloadConfiguration();
json::Array nodeListToJson(std::vector<Node> nodes, const std::string& protocol);
core::json::Array getAllNodes();
core::json::Object resetCluster();
core::Error initialize();

void stopNode();
core::Error deleteNode(const std::string& nodeId);

std::vector<std::string> extractForwardedIps(const std::string& forwarded);
bool verifyRequest(const http::Request* pRequest, boost::shared_ptr<http::Response> pResponse);
bool balanceRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                    const core::r_util::SessionContext& context);

bool proxySessionRpcRequest(boost::shared_ptr<http::Request> pRequest,
                            const std::string& sessionId,
                            const std::string username,
                            http::ResponseHandler onResponse,
                            http::ErrorHandler onError);

bool proxyJobSessionRpcRequest(boost::shared_ptr<http::Request> pRequest,
                               const std::string& sessionId,
                               const std::string username,
                               const std::string jobId,
                               http::ResponseHandler onResponse,
                               http::ErrorHandler onError);

bool needsServerProxy(const std::string& hostname);

void handleStatusJsonRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection);

void initAuditedJobsKey();

} // namespace load_balancer
} // namespace server
} // namespace rstudio

#endif // SERVER_LOAD_BALANCER_HPP

