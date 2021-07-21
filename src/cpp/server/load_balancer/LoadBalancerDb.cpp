/*
 * LoadBalancerDb.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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


#include <boost/algorithm/string/predicate.hpp>
#include <boost/foreach.hpp>
#include <boost/format.hpp>
#include <boost/regex.hpp>

#include <server_core/ServerDatabase.hpp>

//#include "Config.hpp"
#include "LoadBalancerDb.hpp"
#include "NodeResolver.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio
{
namespace server
{
namespace load_balancer
{

namespace
{
   Error verifyConnection(boost::shared_ptr<IConnection>* pConnection)
   {
      if (!*pConnection)
      {
         if (!server_core::database::getConnection(boost::posix_time::seconds(5),
                                                   pConnection))

         {
            return Error(boost::system::errc::timed_out,
                         "Timeout occured while trying to connect to database.",
                         ERROR_LOCATION);
         }
      }
      return Success();
   }

   // database table names
   std::string clusterTable() { return "cluster"; }
   std::string nodeTable() { return "node"; }

   // cluster table column names
   std::string clusterId() { return "id"; }
   std::string clusterKeyHash() { return "key_hash"; }
   std::string clusterProtocol() { return "protocol"; }

   // node table column names
   std::string nodeId() { return "id"; }
   std::string nodeClusterId() { return "cluster_id"; }
   std::string nodeHost() { return "host"; }
   std::string nodePort() { return "port"; }
   std::string nodeIpv4() { return "ipv4"; }
   std::string nodeLastSeen() { return "last_seen"; }
   std::string nodeStatus() { return "status"; }

} // anonymous namespace

Error readNodes(std::vector<Node>* pNodes,
                boost::shared_ptr<IConnection> pConnection)
{
   return readNodes(std::string(), std::string(), std::string(), pNodes, pConnection);
}

Error readNodes(DbNodeStatus status,
                std::vector<Node>* pNodes,
                boost::shared_ptr<IConnection> pConnection)
{
   std::string statusString;
   switch (status)
   {
      case DbNodeStatus::Starting:
         statusString = "Starting";
      case DbNodeStatus::FailedToResolve:
         statusString = "Failed to resolve";
      case DbNodeStatus::Online:
         statusString = "Online";
  
      default:
         statusString = "Offline";
   }
   return readNodes(std::string(), std::string(), statusString, pNodes, pConnection);
}

Error readNodes(const std::string& host,
                const std::string& port,
                std::vector<Node>* pNodes, boost::shared_ptr<IConnection> pConnection)
{
   return readNodes(host, port, std::string(), pNodes, pConnection);
}

Error readNodes(const std::string& host,
                const std::string& port,
                const std::string& status,
                std::vector<Node>* pNodes, boost::shared_ptr<IConnection> pConnection)
{
   Error error = verifyConnection(&pConnection);
   if (error)
      return error;

   error = execAndProcessQuery(pConnection, selectNodeSQL(host, port, status),
   [&pNodes](const Row& row)
   {
      Node node;
      node.id = getRowStringValue(row, nodeId());
      node.clusterId = getRowStringValue(row, nodeClusterId());
      node.host = getRowStringValue(row, nodeHost());
      node.port = getRowStringValue(row, nodePort());
      node.ipv4 = getRowStringValue(row, nodeIpv4());
      node.lastSeen = getRowStringValue(row, nodeLastSeen());
      node.setDbStatus(getRowStringValue(row, nodeStatus()));
      
      pNodes->push_back(node);
   });
   return error;
}

Error readCluster(Cluster* pCluster, boost::shared_ptr<IConnection> pConnection)
{
   Error error = verifyConnection(&pConnection);
   if (error)
      return error;

   *pCluster = Cluster();
   error = execAndProcessQuery(pConnection, selectClusterSQL(),
   [&pCluster](const Row& row)
   {
      if (!pCluster->empty())
      {
         LOG_ERROR_MESSAGE("Unexpected Cluster: found multiple clusters in database. Manual delete required.");
      }
      pCluster->id = getRowStringValue(row, clusterId());
      pCluster->keyHash = getRowStringValue(row, clusterKeyHash());
      pCluster->setProtocol(getRowStringValue(row, clusterProtocol()));
   });
   return error;
}

Error updateClusterDb(Cluster cluster, boost::shared_ptr<IConnection> pConnection)
{
   Error error = verifyConnection(&pConnection);
   if (error)
      return error;
   Transaction transaction(pConnection);
   std::string queryStr("UPDATE " + clusterTable() +
                        " SET " + clusterKeyHash() + " = '" + cluster.keyHash + "', "
                                + clusterProtocol() + " = '" + cluster.getProtocolAsString() + "'");

   Query query = pConnection->query(queryStr);
   error = pConnection->execute(query);
   if (error)
      return error;
   transaction.commit();
   return Success();
}

std::string insertNodeSQL(const Node& node)
{
   return std::string("INSERT INTO " + nodeTable() +
                      "(" + nodeId() + ", " +
                            nodeClusterId() + ", " +
                            nodeHost() + ", " +
                            nodePort() + ", " +
                            nodeIpv4() + ", " +
                            nodeLastSeen() + ", " +
                            nodeStatus() +
                      ") VALUES ('" + node.id + "', '" +
                                     node.clusterId + "', '" +
                                     node.host + "', '" +
                                     node.port + "', '" +
                                     node.ipv4 + "', '" +
                                     node.lastSeen + "', '" +
                                     node.getDbStatus() + "')");
}

std::string selectClusterSQL()
{
   return std::string("SELECT " + clusterId() + ", " + clusterKeyHash() + ", " + clusterProtocol() +
                      " FROM " + clusterTable());
}

std::string selectNodeSQL(const std::string& host,
                          const std::string& port,
                          const std::string& status)
{
   std::string query("SELECT " + nodeId() + ", " +
                                 nodeClusterId() + ", " +
                                 nodeHost() + ", " +
                                 nodePort() + ", " +
                                 nodeIpv4() + ", " +
                                 nodeLastSeen() + ", " +
                                 nodeStatus() +
                     " FROM " + nodeTable());
   if (!host.empty() || !port.empty() || !status.empty())
   {
      query.append(" WHERE ");
      if (!host.empty())
      {
         query.append(nodeHost() + " = '" + host + "'");
         if (!port.empty() || !status.empty())
            query.append(" AND ");
      }
      if (!port.empty())
      {
         query.append(nodePort() + " = '" + port + "'");
         if (!status.empty())
            query.append(" AND ");
      }
      if (!status.empty())
      {
         query.append(nodeStatus() + " = '" + status + "'");
      }
   }
   return query;
}

std::string updateNodeStatusSQL(Node* pNode)
{
   resolveNodeLastSeen(pNode);
   std::string query("UPDATE " + nodeTable() +
                     " SET " + nodeStatus() + " = '" + pNode->getDbStatus() + "', " +
                               nodeLastSeen() + " = '" + pNode->lastSeen + "'" +
                     " WHERE " + nodeId() + " = '" + pNode->id + "' ");
   return query;
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
