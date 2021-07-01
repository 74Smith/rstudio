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

#include <core/Database.hpp>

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

Error readNodes(std::vector<Node>* pNodes)
{
   return readNodes(std::string(), std::string(), std::string(), pNodes);
}

Error readNodes(DbNodeStatus status, std::vector<Node>* pNodes)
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
   return readNodes(std::string(), std::string(), statusString, pNodes);
}

Error readNodes(const std::string& host,
                const std::string& port,
                std::vector<Node>* pNodes)
{
   return readNodes(host, port, std::string(), pNodes);
}

Error readNodes(const std::string& host,
                const std::string& port,
                const std::string& status,
                std::vector<Node>* pNodes)
{
   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(5),
                                             &connection))
   {
      LOG_ERROR_MESSAGE(
          "Could not get nodes -"
          "timed out while attempting to get database dbConnection");
      return Success();
   }

   Transaction transaction(connection);
   Error error = execAndProcessQuery(connection, selectNodeSQL(host, port, status),
   [&pNodes](const Row& row)
   {
      Node node;
      node.id = row.get<std::string>("id");
      node.clusterId = row.get<std::string>("cluster_id");
      node.host = row.get<std::string>("host");
      node.port = row.get<std::string>("port");
      node.lastSeen = row.get<std::string>("last_seen");
      node.setDbStatus(row.get<std::string>("status"));
      pNodes->push_back(node);
   });
   transaction.commit();
   return Success();
}

std::string readHighestNodeId()
{
   std::string query("SELECT id "
                     "FROM node "
                     "ORDER BY id DESC "
                     "FETCH FIRST ROW ONLY");

   boost::shared_ptr<IConnection> connection = server_core::database::getConnection();
   Transaction transaction(connection);

   Rowset rows;
   Error error = execQuery(connection, query, &rows);
   transaction.commit();
   RowsetIterator it = rows.begin();
   if (it == rows.end())
   {
      return "";
   }
   else
   {
      return it->get<std::string>("id");
   }
}

Error updateClusterDb(Cluster cluster)
{
   boost::shared_ptr<IConnection> connection = server_core::database::getConnection();
   Transaction transaction(connection);
   
   std::string queryStr("UPDATE cluster "
                        "SET key_hash = '" + cluster.keyHash + "', "
                        "protocol = '" + cluster.getProtocolAsString() + "'");

   Query query = connection->query(queryStr);
   Error error = connection->execute(query);
   transaction.commit();
   return error;
}

std::string insertNodeSQL(const Node& node)
{
   std::string query("INSERT INTO node "
                     "VALUES ('" +
                     node.id + "', '" + node.clusterId + "', '" + node.host +
                     "', '" + node.port + "', '" + node.lastSeen + "', '" +
                     node.getDbStatus() + "')");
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
                     "port as port, last_seen as last_seen, status as status "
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
