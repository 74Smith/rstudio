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
      node.id = row.get<std::string>("id");
      node.clusterId = row.get<std::string>("cluster_id");
      node.host = row.get<std::string>("host");
      node.port = row.get<std::string>("port");
      node.ipv4 = row.get<std::string>("ipv4");
      node.lastSeen = row.get<std::string>("last_seen");
      node.setDbStatus(row.get<std::string>("status"));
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
      pCluster->id = row.get<std::string>("id");
      pCluster->keyHash = row.get<std::string>("hash");
      pCluster->setProtocol(row.get<std::string>("protocol"));
   });
   return error;
}

Error updateClusterDb(Cluster cluster, boost::shared_ptr<database::IConnection> pConnection)
{
   Error error = verifyConnection(&pConnection);
   if (error)
      return error;
   std::string queryStr("UPDATE cluster "
                        "SET key_hash = '" + cluster.keyHash + "', "
                        "protocol = '" + cluster.getProtocolAsString() + "'");

   Query query = pConnection->query(queryStr);
   error = pConnection->execute(query);
   return error;
}

std::string insertNodeSQL(const Node& node)
{
   std::string query("INSERT INTO node "
                     "VALUES ('" +
                     node.id + "', '" + node.clusterId + "', '" + node.host +
                     "', '" + node.port + "', '" + node.ipv4 + "', '" + node.lastSeen +
                      "', '" + node.getDbStatus() + "')");
   return query;
}

std::string selectClusterSQL()
{
   return std::string("SELECT id as id, key_hash as hash, protocol as protocol "
                      "FROM cluster");
}

std::string selectNodeSQL(const std::string& host,
                          const std::string& port,
                          const std::string& status)
{
   std::string query("SELECT id as id, cluster_id as cluster_id, host as host, "
                     "port as port, ipv4 as ipv4, last_seen as last_seen, status as status "
                     "FROM node");
   if (!host.empty() || !port.empty() || !status.empty())
   {
      query.append(" WHERE ");
      if (!host.empty())
      {
         query.append("host = '" + host + "'");
         if (!port.empty())
            query.append(" AND ");
      }
      if (!port.empty())
      {
         query.append("port = '" + port + "'");
         if (!status.empty())
            query.append(" AND ");
      }
      if (!status.empty())
      {
         query.append("status = '" + status + "'");
      }
   }
   return query;
}

std::string updateNodeStatusSQL(Node* pNode)
{
   resolveNodeLastSeen(pNode);
   std::string query("UPDATE node "
                     "SET status = '" +
                     pNode->getDbStatus() + "', " + "last_seen = '" +
                     pNode->lastSeen + "' " + "WHERE id = '" + pNode->id +
                     "' ");
   return query;
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
