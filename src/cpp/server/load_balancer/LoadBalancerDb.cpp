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

#include <core/DateTime.hpp>

#include <server_core/ServerDatabase.hpp>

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
   static const std::string kClusterTable = "cluster";
   static const std::string kNodeTable = "node";

   // cluster table column names
   static const std::string kClusterId = "id";
   static const std::string kClusterKeyHash = "key_hash";
   static const std::string kClusterProtocol = "protocol";

   // node table column names
   static const std::string kNodeId = "id";
   static const std::string kNodeClusterId = "cluster_id";
   static const std::string kNodeHost = "host";
   static const std::string kNodePort = "port";
   static const std::string kNodeIpv4 = "ipv4";
   static const std::string kNodeLastSeen = "last_seen";
   static const std::string kNodeStatus = "status";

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
      node.id = getRowStringValue(row, kNodeId);
      node.clusterId = getRowStringValue(row, kNodeClusterId);
      node.host = getRowStringValue(row, kNodeHost);
      node.port = getRowStringValue(row, kNodePort);
      node.ipv4 = getRowStringValue(row, kNodeIpv4);
      node.lastSeen = getRowStringValue(row, kNodeLastSeen);
      node.setDbStatus(getRowStringValue(row, kNodeStatus));
      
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
      pCluster->id = getRowStringValue(row, kClusterId);
      pCluster->keyHash = getRowStringValue(row, kClusterKeyHash);
      pCluster->setProtocol(getRowStringValue(row, kClusterProtocol));
   });
   return error;
}

Error updateClusterDb(Cluster cluster, boost::shared_ptr<IConnection> pConnection)
{
   Error error = verifyConnection(&pConnection);
   if (error)
      return error;
   Transaction transaction(pConnection);
   std::string queryStr("UPDATE " + kClusterTable +
                        " SET " + kClusterKeyHash + " = '" + cluster.keyHash + "', "
                                + kClusterProtocol + " = '" + cluster.getProtocolAsString() + "'");

   Query query = pConnection->query(queryStr);
   error = pConnection->execute(query);
   if (error)
      return error;
   transaction.commit();
   return Success();
}

Error updateNodeLastSeenDb(const std::string& id, boost::shared_ptr<IConnection> pConnection)
{
   Error error = verifyConnection(&pConnection);
   if (error)
      return error;

   Transaction transaction(pConnection);
   Query query = pConnection->query(
      "UPDATE " + kNodeTable +
      " SET " + kNodeLastSeen + " = '"  + 
         date_time::format(boost::posix_time::second_clock::universal_time(),
                           date_time::kIso8601Format) +
      "' WHERE " + kNodeId + " = '" + id + "'");
   error = pConnection->execute(query);

   if (error)
      return error;
   
   if (!query.getAffectedRows())
   {
      LOG_ERROR_MESSAGE("Attempt to set Last Seen value for node " + id +
         " but node was not found in database. Server restart or reload required.");
   }
   transaction.commit();

   return Success();
}

Error deleteNodeDb(const std::string& id,
                   boost::shared_ptr<database::IConnection> pConnection)
{
   Error error = verifyConnection(&pConnection);
   if (error)
      return error;

   Transaction transaction(pConnection);
   Query query = pConnection->query("DELETE FROM " + kNodeTable + " WHERE ID = '" + id + "'");
   error = pConnection->execute(query);

   if (error)
   {
      error.addProperty("description", "Failed to remove node " + id + " from the database.");
      return error;
   }

   if (!query.getAffectedRows())
   {
      LOG_ERROR_MESSAGE("Attempted to delete node " + id + " from the database, but the node was not found.");
   }
   transaction.commit();

   return Success();
}

std::string insertClusterSQL(const Cluster& cluster)
{
   return std::string("INSERT INTO " + kClusterTable +
                      "(" + kClusterId + ", " +
                            kClusterKeyHash + "," +
                            kClusterProtocol +
                      ") VALUES ('" + cluster.id + "', '" +
                                      cluster.keyHash + "', '" +
                                      cluster.getProtocolAsString() + "')");
}

std::string insertNodeSQL(const Node& node)
{
   return std::string("INSERT INTO " + kNodeTable +
                      "(" + kNodeId + ", " +
                            kNodeClusterId + ", " +
                            kNodeHost + ", " +
                            kNodePort + ", " +
                            kNodeIpv4 + ", " +
                            kNodeLastSeen + ", " +
                            kNodeStatus +
                      ") VALUES ('" + node.id + "', '" +
                                     node.clusterId + "', '" +
                                     node.host + "', '" +
                                     node.port + "', '" +
                                     node.ipv4 + "', '" +
                                     node.lastSeen + "', '" +
                                     node.getDbStatus() + "')");
}

std::string lockClusterSQL(const std::string& lockMode)
{
   std::string query("LOCK " + kClusterTable);

   // the default mode is ACCESS EXCLUSIVE
   if (!lockMode.empty())
   {
      query.append( " IN " + lockMode + " MODE");
   }

   return query;
}

std::string selectClusterSQL()
{
   return std::string("SELECT " + kClusterId + ", " + kClusterKeyHash + ", " + kClusterProtocol +
                      " FROM " + kClusterTable);
}

std::string selectNodeSQL(const std::string& host,
                          const std::string& port,
                          const std::string& status)
{
   std::string query("SELECT " + kNodeId + ", " +
                                 kNodeClusterId + ", " +
                                 kNodeHost + ", " +
                                 kNodePort + ", " +
                                 kNodeIpv4 + ", " +
                                 kNodeLastSeen + ", " +
                                 kNodeStatus +
                     " FROM " + kNodeTable);
   if (!host.empty() || !port.empty() || !status.empty())
   {
      query.append(" WHERE ");
      if (!host.empty())
      {
         query.append(kNodeHost + " = '" + host + "'");
         if (!port.empty() || !status.empty())
            query.append(" AND ");
      }
      if (!port.empty())
      {
         query.append(kNodePort + " = '" + port + "'");
         if (!status.empty())
            query.append(" AND ");
      }
      if (!status.empty())
      {
         query.append(kNodeStatus + " = '" + status + "'");
      }
   }
   return query;
}

std::string updateNodeIpv4(Node* pNode)
{
   resolveNodeLastSeen(pNode);
   std::string query("UPDATE " + kNodeTable +
                     " SET " + kNodeIpv4 + " = '" + pNode->ipv4 + "', " +
                               kNodeLastSeen + " = '" + pNode->lastSeen + "'" +
                     " WHERE " + kNodeId + " = '" + pNode->id + "' ");
   return query;
}

std::string updateNodeStatusSQL(Node* pNode)
{
   resolveNodeLastSeen(pNode);
   std::string query("UPDATE " + kNodeTable +
                     " SET " + kNodeStatus + " = '" + pNode->getDbStatus() + "', " +
                               kNodeLastSeen + " = '" + pNode->lastSeen + "'" +
                     " WHERE " + kNodeId + " = '" + pNode->id + "' ");
   return query;
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
