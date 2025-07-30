/*
 * LoadBalancerDb.hpp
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

#ifndef SERVER_LOAD_BALANCER_DB_HPP
#define SERVER_LOAD_BALANCER_DB_HPP

#include <string>
#include <vector>

#include <core/Database.hpp>

#include <shared_core/Error.hpp>
#include <server/load_balancer/Node.hpp>

namespace rstudio {
namespace server {
namespace load_balancer {

Error readNodes(std::vector<Node>* pNodes,
                boost::shared_ptr<database::IConnection> pConnection);
Error readNodes(DbNodeStatus status,
                std::vector<Node>* pNodes,
                boost::shared_ptr<database::IConnection> pConnection);
Error readNodes(const std::string& host,
                const std::string& port,
                std::vector<Node>* pNodes,
                boost::shared_ptr<database::IConnection> pConnection);
Error readNodes(const std::string& host,
                const std::string& port,
                const std::string& status,
                std::vector<Node>* pNodes,
                boost::shared_ptr<database::IConnection> pConnection);

Error readCluster(Cluster* pCluster, boost::shared_ptr<database::IConnection> pConnection);

Error readLauncherKeys(std::string* pPublicKey,
                       std::string* pPrivateKey,
                       boost::shared_ptr<database::IConnection> pConnection);

Error updateClusterDb(Cluster cluster,
                      boost::shared_ptr<database::IConnection> pConnection);
Error upgradeClusterDb(Cluster cluster,
                       boost::shared_ptr<database::IConnection> pConnection);
Error updateNodeLastSeenDb(const std::string& id,
                           boost::shared_ptr<database::IConnection> pConnection);

Error deleteNodeDb(const std::string& id,
                   boost::shared_ptr<database::IConnection> pConnection);

std::string insertClusterSQL(const Cluster& cluster);
std::string insertNodeSQL(const Node& node);

std::string lockClusterSQL(const std::string& lockMode = std::string());

std::string selectClusterSQL();
std::string selectNodeSQL(const std::string& host,
                          const std::string& port,
                          const std::string& status);

std::string updateNodeIpv4(Node* pNode);
std::string updateNodeStatusSQL(Node* pNode);

Error verifyConnection(boost::shared_ptr<rstudio::core::database::IConnection>* pConnection, const std::string& message);

} // namespace load_balancer
} // namespace server
} // namespace rstudio

#endif // SERVER_LOAD_BALANCER_DB_HPP

