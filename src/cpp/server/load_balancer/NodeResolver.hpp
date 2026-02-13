/*
 * NodeResolver.hpp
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

#ifndef SERVER_LOAD_BALANCER_NODE_RESOLVER_HPP
#define SERVER_LOAD_BALANCER_NODE_RESOLVER_HPP

#include <string>

#include <server/load_balancer/Node.hpp>

#include <server/ServerOptions.hpp>

namespace rstudio {
namespace server {
namespace load_balancer {

constexpr const char* kIpTypeV4 = "ipv4";
constexpr const char* kIpTypeV6 = "ipv6";
constexpr const char* kIpTypeAny = "any";

Cluster resolveCluster(const std::string& launcherPub, const std::string& launcherPem,
                       bool sslEnabled, bool verifySslCerts);
core::Error resolveLauncherKeys(Cluster* pCluster);

int getNextId(const std::vector<Node>& nodes);

core::Error getDefaultHost(const Cluster& cluster, std::string* pHost, std::string* pIp=nullptr);
void getDefaultPort(const Cluster& cluster, std::string* pPort);
core::Error resolveIp(Node* pNode, const std::string& logDesc);

Node resolveNode(int id, const Cluster& cluster, const std::string& nodeText);
               
void resolveNodeLastSeen(Node* pNode);

} // namespace load_balancer
} // namespace server
} // namespace rstudio

#endif // SERVER_LOAD_BALANCER_NODE_RESOLVER_HPP

