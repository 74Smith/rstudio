/*
 * LoadBalancerDb.cpp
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


#include <boost/algorithm/string/predicate.hpp>
#include <boost/foreach.hpp>
#include <boost/format.hpp>
#include <boost/regex.hpp>

#include <core/DateTime.hpp>

#include <server_core/ServerDatabase.hpp>
#include <server_core/http/SecureCookie.hpp>

#include "LoadBalancerDb.hpp"
#include "NodeResolver.hpp"
#include <server/load_balancer/Config.hpp>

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
   // database table names
   static const std::string kClusterTable = "cluster";
   static const std::string kNodeTable = "node";

   // cluster table column names
   static const std::string kClusterId = "id";
   static const std::string kClusterKeyHash = "key_hash";
   static const std::string kClusterProtocol = "protocol";
   static const std::string kClusterSecureCookieKey = "secure_cookie_key";
   static const std::string kClusterLauncherpem = "launcher_pem";
   static const std::string kClusterLauncherpub = "launcher_pub";
   static const std::string kClusterPositronVersion = "positron_version";

   // node table column names
   static const std::string kNodeId = "id";
   static const std::string kNodeClusterId = "cluster_id";
   static const std::string kNodeHost = "host";
   static const std::string kNodePort = "port";
   static const std::string kNodeIpv4 = "ipv4";
   static const std::string kNodeLastSeen = "last_seen";
   static const std::string kNodeStatus = "status";

} // anonymous namespace

Error verifyConnection(boost::shared_ptr<IConnection>* pConnection, const std::string& message)
{
   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), pConnection))
   {
      LOG_DEBUG_MESSAGE("Load-balancer verify connection failed");

      return Error(boost::system::errc::timed_out,
                   "Timeout occured while trying to connect to database: " + message,
                   ERROR_LOCATION);
   }
   return Success();
}

Error readNodes(std::vector<Node>* pNodes,
                boost::shared_ptr<IConnection> pConnection)
{
   return readNodes(std::string(), std::string(), std::string(), pNodes, pConnection);
}

Error readNodes(StatusCode status,
                std::vector<Node>* pNodes,
                boost::shared_ptr<IConnection> pConnection)
{
   std::string statusString = DbNodeStatus::codeToString(status);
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
   Error error = execAndProcessQuery(pConnection, selectNodeSQL(host, port, status),
   [&pNodes](const Row& row)
   {
      Node node;
      node.id = getRowStringValue(row, kNodeId);
      node.clusterId = getRowStringValue(row, kNodeClusterId);
      node.host = getRowStringValue(row, kNodeHost);
      node.port = getRowStringValue(row, kNodePort);
      node.ip = getRowStringValue(row, kNodeIpv4);
      node.lastSeen = getRowStringValue(row, kNodeLastSeen);
      node.setDbStatus(getRowStringValue(row, kNodeStatus));
      
      pNodes->push_back(node);
   });
   return error;
}

Error readCluster(Cluster* pCluster, boost::shared_ptr<IConnection> pConnection)
{
   *pCluster = Cluster();

   Error error = execAndProcessQuery(pConnection, selectClusterSQL(),
   [&pCluster](const Row& row)
   {
      if (!pCluster->empty())
      {
         LOG_ERROR_MESSAGE("Unexpected Cluster: found multiple clusters in database. Manual delete required.");
      }
      pCluster->id = getRowStringValue(row, kClusterId);
      pCluster->keyHash = getRowStringValue(row, kClusterKeyHash);
      pCluster->setProtocol(getRowStringValue(row, kClusterProtocol));
      pCluster->secureCookieKey = getRowStringValue(row, kClusterSecureCookieKey);
      pCluster->launcherPem = getRowStringValue(row, kClusterLauncherpem);
      pCluster->launcherPub = getRowStringValue(row, kClusterLauncherpub);
      pCluster->positronVersion = getRowStringValue(row, kClusterPositronVersion);
   });
   return error;
}

Error readLauncherKeys(std::string* pPublicKey, std::string* pPrivateKey,
                       boost::shared_ptr<IConnection> pConnection)
{
   Cluster cluster = Cluster();
   Error error = readCluster(&cluster, pConnection);
   if (error)
   {
      error.addProperty("description", "Reading launcher keys");
      return error;
   }
   *pPrivateKey = cluster.launcherPem;
   *pPublicKey = cluster.launcherPub;
   return Success();
}

Error updateClusterDb(Cluster cluster, boost::shared_ptr<IConnection> pConnection)
{
   std::string queryStr("UPDATE " + kClusterTable +
                        " SET " + kClusterKeyHash + " = :key_hash, "
                                + kClusterSecureCookieKey + " = :secure_cookie_key, "
                                + kClusterLauncherpem + " = :launcher_pem, "
                                + kClusterLauncherpub + " = :launcher_pub, "
                                + kClusterProtocol + " = :protocol, "
                                + kClusterPositronVersion + " = :positron_version");

   Query query = pConnection->query(queryStr)
      .withInput(cluster.keyHash, "key_hash")
      .withInput(cluster.secureCookieKey, "secure_cookie_key")
      .withInput(cluster.launcherPem, "launcher_pem")
      .withInput(cluster.launcherPub, "launcher_pub")
      .withInput(cluster.getProtocolAsString(), "protocol")
      .withInput(cluster.positronVersion, "positron_version");

   Error error = pConnection->execute(query);
   if (error)
   {
      error.addProperty("description", "Updating cluster table");
      return error;
   }
   return Success();
}

// on upgrade from versions prior to 2023.09.0, we need to insert the keys into the cluster table
Error upgradeClusterDb(Cluster cluster, boost::shared_ptr<IConnection> pConnection)
{
   std::string queryStr("UPDATE " + kClusterTable +
                        " SET " + kClusterSecureCookieKey + " = '" + cluster.secureCookieKey + "', "
                                + kClusterLauncherpem + " = '" + cluster.launcherPem + "', "
                                + kClusterLauncherpub + " = '" + cluster.launcherPub + "'");
   Query query = pConnection->query(queryStr);
   Error error = pConnection->execute(query);
   if (error)
   {
      error.addProperty("description", "Upgrading cluster table");
   }
   return error;
}

Error updateNodeLastSeenDb(const std::string& id, boost::shared_ptr<IConnection> pConnection)
{
   Query query = pConnection->query(
      "UPDATE " + kNodeTable +
      " SET " + kNodeLastSeen + " = '"  + 
         date_time::format(boost::posix_time::second_clock::universal_time(),
                           date_time::kIso8601Format) +
      "' WHERE " + kNodeId + " = '" + id + "'");
   Error error = pConnection->execute(query);

   if (error)
   {
      error.addProperty("description", "Updating node's last seen time");
      return error;
   }
   
   if (!query.getAffectedRows())
   {
      LOG_ERROR_MESSAGE("Attempt to set Last Seen value for node " + id +
         " but node was not found in database. Server restart or reload required.");
   }
   return Success();
}

Error deleteNodeDb(const std::string& id,
                   boost::shared_ptr<database::IConnection> pConnection)
{
   Query query = pConnection->query("DELETE FROM " + kNodeTable + " WHERE ID = '" + id + "'");
   Error error = pConnection->execute(query);

   if (error)
   {
      error.addProperty("description", "Failed to remove node " + id + " from the database.");
      return error;
   }

   if (!query.getAffectedRows())
   {
      LOG_ERROR_MESSAGE("Attempted to delete node " + id + " from the database, but the node was not found.");
   }

   return Success();
}

std::string insertClusterSQL(const Cluster& cluster)
{
   return std::string("INSERT INTO " + kClusterTable +
                      "(" + kClusterId + ", " +
                            kClusterKeyHash + "," +
                            kClusterProtocol + "," +
                            kClusterSecureCookieKey +  "," +
                            kClusterLauncherpem + "," +
                            kClusterLauncherpub + "," +
                            kClusterPositronVersion +
                      ") VALUES ('" + cluster.id + "', '" +
                                      cluster.keyHash + "', '" +
                                      cluster.getProtocolAsString() + "', '" +
                                      cluster.secureCookieKey +  "', '" +
                                      cluster.launcherPem + "', '" +
                                      cluster.launcherPub + "', '" +
                                      cluster.positronVersion + "')");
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
                                     node.ip + "', '" +
                                     node.lastSeen + "', '" +
                                     node.dbStatus.serialize() + "')");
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
   return std::string("SELECT " + kClusterId + ", " +
                                  kClusterKeyHash + ", " +
                                  kClusterProtocol + ", " +
                                  kClusterSecureCookieKey + ", " +
                                  kClusterLauncherpem + ", " +
                                  kClusterLauncherpub + ", " +
                                  kClusterPositronVersion +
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
         query.append("(" + kNodeStatus + " = '" + status + "' OR " + kNodeStatus + " LIKE '" + status + "|%')");
      }
   }
   return query;
}

std::string updateNodeIp(Node* pNode)
{
   resolveNodeLastSeen(pNode);
   std::string query("UPDATE " + kNodeTable +
                     " SET " + kNodeIpv4 + " = '" + pNode->ip + "', " +
                               kNodeLastSeen + " = '" + pNode->lastSeen + "'" +
                     " WHERE " + kNodeId + " = '" + pNode->id + "' ");
   return query;
}

std::string updateNodeStatusSQL(Node* pNode)
{
   resolveNodeLastSeen(pNode);
   std::string query("UPDATE " + kNodeTable +
                     " SET " + kNodeStatus + " = '" + pNode->dbStatus.serialize() + "', " +
                               kNodeLastSeen + " = '" + pNode->lastSeen + "'" +
                     " WHERE " + kNodeId + " = '" + pNode->id + "' ");
   return query;
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
