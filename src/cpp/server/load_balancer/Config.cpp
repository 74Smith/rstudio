/*
 * Config.cpp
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

#include "Config.hpp"

#include <set>
#include <iostream>

#include <boost/algorithm/string/predicate.hpp>
#include <boost/foreach.hpp>
#include <boost/format.hpp>
#include <boost/regex.hpp>

#include <core/Algorithm.hpp>
#include <core/FileSerializer.hpp>
#include <core/Log.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/Xdg.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server_core/http/SecureCookie.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/SafeConvert.hpp>

#include "NodeResolver.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace load_balancer {

namespace {

Error invalidLineError(const std::string& line, const ErrorLocation& location)
{
   std::string configPath = core::system::xdg::systemConfigFile(kLoadBalancerConfig)
           .getAbsolutePath();
   return systemError(
      boost::system::errc::protocol_error,
      "Invalid line in " + configPath + " config file: " +
      line + "; Lines must either be section headers or a "
      "value within a section.",
      location);
}

std::string selectClusterSQL()
{
   return std::string("SELECT id as id, key_hash as hash, protocol as protocol "
                      "FROM cluster");
}

std::string selectNodeSQL(const std::string& host, const std::string& port)
{
   std::string query("SELECT id as id, cluster_id as cluster_id, host as host, port as port, last_seen as last_seen, status as status "
                     "FROM node");
   if (!host.empty() || !port.empty())
   {
      query.append(" WHERE ");
      if (!host.empty())
      {
         query.append("host = '" + host + "'");
         if (!port.empty())
            query.append(" AND ");
      }
      if (!port.empty())
         query.append("port = '" + port + "'");
   }
   LOG_INFO_MESSAGE("selectNodeSQL >" + query + "<");
   return query;
}

std::string updateNodeStatusSQL(Node* pNode)
{
   resolveNodeLastSeen(pNode);
   std::string query("UPDATE node "
                     "SET status = '" + pNode->getDbStatus() + "', " +
                     "last_seen = '" + pNode->lastSeen + "' " + 
                     "WHERE id = '" + pNode->id + "' ");
   LOG_DEBUG_MESSAGE("Preparing status update as: " + query);
   return query;
}

std::string insertNodeSQL(const Node& node)
{
   std::string query("INSERT INTO node "
                     "VALUES ('" +
                     node.id + "', '" +
                     node.clusterId + "', '" +
                     node.host + "', '" +
                     node.port + "', '" +
                     node.lastSeen + "', '" +
                     node.getDbStatus() + "')");
   LOG_DEBUG_MESSAGE("Prepaing insert node SQL as: " + query);
   return query;
}


void execQuery(const std::string& query, const std::string& errorDescription)
{
   boost::shared_ptr<IConnection> pConnection = server_core::database::getConnection();
   Transaction transaction(pConnection);
   Error error = execQuery(pConnection, query);
   transaction.commit();
   if (error)
   {
      error.addProperty("description", errorDescription);
      LOG_ERROR(error);
   }
}

} // anonymous namespace


Error Config::read()
{
   LOCK_MUTEX(mutex_)
   {
      // clear existing data
      localNode_ = Node();
      localDbNode_ = Node();
      nodes_.clear();
      ipAddresses_.clear();
      balancer_ = BalancerSessions;
      balancerScript_ = FilePath();
      diagnostics_ = DiagnosticsNone;

      Error error = initCluster();
      error = initLocalNode();
      if (error)
      {
         LOG_ERROR(error);
      }
      else if (localDbNode_.dbStatus == DbNodeStatus::Starting)
      {
         localDbNode_.dbStatus = DbNodeStatus::Online;
         execQuery(updateNodeStatusSQL(&localDbNode_),
                   "Could not update node status to " + localNode_.getDbStatus() +
                   ". Database may contain incorrect status.");
      }

      // check for load balancer config file
      FilePath configFile = core::system::xdg::systemConfigFile(kLoadBalancerConfig);
      if (configFile.exists())
      {
         // determine the port we are listening on
         bool sslEnabled = getServerBoolOption(kSslEnabled);
         std::string wwwPort = server::options().wwwPort(sslEnabled);

         // read file
         std::vector<std::string> lines;
         Error error = core::readStringVectorFromFile(configFile, &lines);
         if (error)
            return error;

         // parse config settings
         std::string section;
         std::string balancer;
         std::string diagnostics;
         std::string connectionTimeout;
         std::string verifySslCerts;
         BOOST_FOREACH(const std::string& line, lines)
         {
            // skip comments
            if (boost::algorithm::starts_with(line, "#"))
               continue;

            // check for a section
            boost::regex re("\\[\\s*([\\d\\w\\-]+)\\s*\\]");
            boost::smatch matches;
            if (boost::regex_match(line, matches, re))
            {
               std::string name = string_utils::toLower(matches[1]);
               if (name == "config" || name == "nodes")
               {
                  section = name;
               }
               else
               {
                  return systemError(
                      boost::system::errc::protocol_error,
                      "Unknown section name in "
                      kLoadBalancerConfig ": '" + name + "'.",
                      ERROR_LOCATION);
               }
            }
            else if (section == "config")
            {
               boost::regex re("\\s*([\\w\\d\\-]+)\\s*=\\s*([\\w\\d\\-]+)");
               boost::smatch matches;
               if (boost::regex_match(line, matches, re))
               {
                  std::string name = matches[1];
                  if (name == "balancer")
                  {
                     balancer = matches[2];
                  }
                  else if (name == "diagnostics")
                  {
                     diagnostics = matches[2];
                  }
                  else if (name == "timeout")
                  {
                     connectionTimeout = matches[2];
                  }
                  else if (name == "verify-ssl-certs")
                  {
                     verifySslCerts = matches[2];
                  }
                  else
                  {
                     return systemError(
                         boost::system::errc::protocol_error,
                         "Unrecognized field in [config] section: " + name,
                         ERROR_LOCATION);
                  }
               }
               else
               {
                  return invalidLineError(line, ERROR_LOCATION);
               }
            }
            else if (section == "nodes")
            {
               Node node = resolveNode(localCluster_, line);
               if (!node.empty())
               {
                  nodes_.push_back(node);
                  ipAddresses_.insert(node.ipv4);
               }
               else
               {
                  LOG_WARNING_MESSAGE(
                     "Invalid node specifier found in "
                     kLoadBalancerConfig ": '" + line + "'. This "
                     "node will be ignored.");
               }
            }
            else
            {
               return invalidLineError(line, ERROR_LOCATION);
            }
         }

         // determine the local ip
         std::vector<core::system::posix::IpAddress> addresses;
         error = core::system::ipAddresses(&addresses);
         if (error)
            return error;
         BOOST_FOREACH(const core::system::posix::IpAddress address, addresses)
         {
            // create a temporary "node" that represents this host
            Node localNode(address.Name, address.Address, wwwPort);

            // find the node in the cluster that corresponds to it, if we can
            auto clusterNode = std::find(nodes_.begin(), nodes_.end(), localNode);
            if (clusterNode != nodes_.end())
            {
               // note that we need to use the node we found in the cluster (not the temporary node)
               // since it will have the external hostname
               localNode_ = *clusterNode;
               break;
            }
         }

         // fatal error if we don't have a local ip
         if (localNode_.empty())
         {
            return systemError(
              boost::system::errc::address_not_available,
              "Load balancer configuration error: This server's address and "
              "port were not found within the list of available nodes. "
              "Please ensure that the nodes defined in "
              kLoadBalancerConfig " include one of this machine's "
              "addresses (use the ifconfig or ip address utility to enumerate the addresses)",
              ERROR_LOCATION);
         }

         // do additional validation
         if (!balancer.empty())
         {
            if (balancer == "sessions")
               balancer_ = BalancerSessions;
            else if (balancer == "system-load")
               balancer_ = BalancerLoad;
            else if (balancer == "user-hash")
               balancer_ = BalancerHashed;
            else if (balancer == "custom")
            {
               balancer_ = BalancerCustom;
               balancerScript_ = getServerPathOption(kServerBalancerPath);
               if (!balancerScript_.exists())
               {
                  return systemError(
                    boost::system::errc::no_such_file_or_directory,
                    "The load balancer type is 'custom' however the balancer "
                    "script  (" + balancerScript_.getAbsolutePath() + ") is "
                    "missing.",
                    ERROR_LOCATION);
               }
            }
            else
            {
               return systemError(
                 boost::system::errc::invalid_argument,
                 "Invalid value (" + balancer + ") for balancer in "
                 kLoadBalancerConfig " (valid values are 'sessions', "
                 "'system-load', 'user-hash', or 'custom')",
                 ERROR_LOCATION);
            }
         }
         else
         {
            balancer_ = BalancerSessions;
         }

         if (!diagnostics.empty())
         {
            if (diagnostics == "stderr")
            {
               diagnostics_ = DiagnosticsStderr;
            }
            else if (diagnostics == "tmp")
            {
               diagnostics_ = DiagnosticsTmp;
            }
            else
            {
               return systemError(
                 boost::system::errc::invalid_argument,
                 "Invalid value (" + diagnostics + ") for diagnostics in "
                 kLoadBalancerConfig " (valid values are 'stderr' and 'tmp')",
                 ERROR_LOCATION);
            }
         }
         else
         {
            diagnostics_ = DiagnosticsNone;
         }

         if (!connectionTimeout.empty())
         {
            int timeout = safe_convert::stringTo<int>(connectionTimeout, 10);
            if (timeout > 0)
               connectionTimeout_ = boost::posix_time::seconds(timeout);
            else
               connectionTimeout_ = boost::posix_time::time_duration(boost::posix_time::pos_infin);
         }
         else
         {
            connectionTimeout_ = boost::posix_time::seconds(10);
         }

         if (verifySslCerts.empty())
            verifySslCerts_ = true;
         else
            verifySslCerts_ = (verifySslCerts != "0");

         // validate that there is a secure-cookie-key and that it
         // has the correct permissions
         // sudo sh -c "echo `uuid` > /etc/rstudio/secure-cookie-key"
         // sudo chmod 0600 /etc/rstudio/secure-cookie-key
         FilePath cookieKeyOverride = server::options().secureCookieKeyFile();
         FilePath cookieKey = cookieKeyOverride.isEmpty() ?
                                 core::system::xdg::systemConfigFile("secure-cookie-key") :
                                 cookieKeyOverride;
         if (cookieKey.exists())
         {
            using namespace core::system;
            FileMode fileMode = FileMode::USER_READ_WRITE_ALL_READ;
            Error error = cookieKey.getFileMode(fileMode);
            if (error && (error.getCode() != boost::system::errc::not_supported))
               return error;

            if (fileMode != FileMode::USER_READ_WRITE)
            {
               return systemError(
                  boost::system::errc::permission_denied,
                  "The config file " + cookieKey.getAbsolutePath() + " must have "
                  "user read/write permissions (to protect its contents). "
                  "Please change it's permissions to user read/write as "
                  "follows: sudo chmod 0600 " + cookieKey.getAbsolutePath(),
                  ERROR_LOCATION);
            }
         }
         else
         {
            return systemError(
               boost::system::errc::no_such_file_or_directory,
               "The config file " + cookieKey.getAbsolutePath() + " must be "
               "provided for all servers defined as load-balancer nodes. "
               "Create this file, write a unique key (e.g. a uuid) into it "
               "and change it's file permissions to user read/write "
               "as follows: sudo chmod 0600 " + cookieKey.getAbsolutePath(),
               ERROR_LOCATION);
         }
      }
      else
      {

      }
   }
   END_LOCK_MUTEX

   return Success();
}

Node Config::localNode() const
{
   Node localNode;
   LOCK_MUTEX(mutex_)
   {
      localNode = localNode_;
   }
   END_LOCK_MUTEX

   return localNode;
}

std::set<std::string> Config::ipAddresses() const
{
   std::set<std::string> ipAddresses;
   LOCK_MUTEX(mutex_)
   {
      ipAddresses = ipAddresses_;
   }
   END_LOCK_MUTEX

   return ipAddresses;
}

std::set<std::string> Config::hosts() const
{
   std::set<std::string> hosts;
   LOCK_MUTEX(mutex_)
   {
      BOOST_FOREACH(const Node& node, nodes_)
      {
         hosts.insert(node.toString());
      }
   }
   END_LOCK_MUTEX

   return hosts;
}

Balancer Config::balancer() const
{
   Balancer balancer = BalancerSessions;
   LOCK_MUTEX(mutex_)
   {
      balancer = balancer_;
   }
   END_LOCK_MUTEX

   return balancer;
}

FilePath Config::balancerScript() const
{
   FilePath balancerScript;
   LOCK_MUTEX(mutex_)
   {
      balancerScript = balancerScript_;
   }
   END_LOCK_MUTEX

   return balancerScript;
}

Diagnostics Config::diagnostics() const
{
   Diagnostics diagnostics = DiagnosticsNone;

   LOCK_MUTEX(mutex_)
   {
      diagnostics = diagnostics_;
   }
   END_LOCK_MUTEX

   return diagnostics;

}

boost::posix_time::time_duration Config::connectionTimeout() const
{
   boost::posix_time::time_duration connectionTimeout;

   LOCK_MUTEX(mutex_)
   {
      connectionTimeout = connectionTimeout_;
   }
   END_LOCK_MUTEX

   return connectionTimeout;
}

bool Config::verifySslCerts() const
{
   bool verifySslCerts = false;

   LOCK_MUTEX(mutex_)
   {
      verifySslCerts = verifySslCerts_;
   }
   END_LOCK_MUTEX

   return verifySslCerts;
}

bool Config::clusterInitialized()
{
   if (!localCluster_.empty())
      return true;

   Cluster cluster;
   Error error = queryForCluster();
   if (error)
   {
      error.addProperty("description", "Could not verify cluster is initialized");
      LOG_ERROR(error);
   }

   return !localCluster_.empty();
}

bool Config::localNodeInitialized()
{
   LOG_INFO_MESSAGE("checking if local node initialized...");
   if (!localDbNode_.empty())
      return true;

   Node node;
   getDefaultHost(localCluster_, &node.host);
   getDefaultPort(localCluster_, &node.port);
   Error error = readNode(node.host, node.port, &localDbNode_);
   if (error)
   {
      error.addProperty("description", "Could not verify node is initialized");
      LOG_ERROR(error);
   }
   LOG_DEBUG_MESSAGE("Completed reading node...");
   if (!localDbNode_.empty())
      LOG_DEBUG_MESSAGE("Found node, setting variable to true");
   else
      LOG_DEBUG_MESSAGE("node not found");

   return !localDbNode_.empty();
}

Error Config::readNode(const std::string& host, const std::string& port, Node* pNode)
{
   LOG_INFO_MESSAGE("Querying for local node with host >" + host + "< and port >" + port + "<");

   boost::shared_ptr<IConnection> pConnection = server_core::database::getConnection();
   Transaction transaction(pConnection);
   Error error =
   execAndProcessQuery(pConnection, selectNodeSQL(host, port), [pNode](const Row& row) {
      pNode->id = row.get<std::string>("id");
      pNode->clusterId = row.get<std::string>("cluster_id");
      pNode->host = row.get<std::string>("host");
      pNode->port = row.get<std::string>("port");
      pNode->lastSeen = row.get<std::string>("last_seen");
      pNode->setDbStatus(row.get<std::string>("status"));
      LOG_INFO_MESSAGE("processing node...");
   });
   if (error)
   {
      error.addProperty("description", "Could not query for node with host " + host + " and port " + port + ".");
      return error;
   }
   transaction.commit();

   return Success();
}

Error Config::initCluster()
{
   if (!clusterInitialized())
   {
      LOG_INFO_MESSAGE("Cluster not found, performing INSERT");
      boost::shared_ptr<IConnection> connection = server_core::database::getConnection();
      Transaction transaction(connection);
   
      localCluster_ = resolveCluster(getServerBoolOption(kSslEnabled), verifySslCerts_);

      Query query = connection->query("INSERT INTO cluster VALUES (:id, :keyHash, :protocol)")
            .withInput(localCluster_.id)
            .withInput(localCluster_.keyHash)
            .withInput(localCluster_.getProtocolAsString());
      Error error = connection->execute(query);
      if (error)
      {
         error.addProperty("description", "Could not insert cluster table");
         return error;
      }
      transaction.commit();
   }
   else
   {
      LOG_INFO_MESSAGE("Cluster has already been initialized.");
   }

   return Success();
}

Error Config::initLocalNode()
{
   if (!localNodeInitialized())
   {
      LOG_INFO_MESSAGE("Local node not found, performing INSERT");

      if (!clusterInitialized())
      {
         LOG_ERROR_MESSAGE("Cluster must be initiated before node.");
         return Success();
      }

      localDbNode_ = resolveNode(localCluster_, std::string());
      execQuery(insertNodeSQL(localDbNode_), "Could not insert node with host " + localDbNode_.host + ". ");
   }
   else
   {
      localDbNode_.dbStatus = DbNodeStatus::Starting;
      execQuery(updateNodeStatusSQL(&localDbNode_), "Could not update node status to " + localNode_.getDbStatus());

      if (localDbNode_.ipv4.empty())
      {
         resolveIpv4(&localDbNode_);
         if (localDbNode_.dbStatus != DbNodeStatus::Starting)
            execQuery(updateNodeStatusSQL(&localDbNode_), "Could not update node status to " + localNode_.getDbStatus());
      }
   }

   // verify key hash

   return Success();
}

Error Config::queryForCluster()
{
   localCluster_ = Cluster();
   boost::shared_ptr<IConnection> pConnection = server_core::database::getConnection();
   Transaction transaction(pConnection);
   execAndProcessQuery(pConnection, selectClusterSQL(), [&](const Row& row) {
      std::string id = row.get<std::string>("id");
      if (id != "1")
      {
         LOG_ERROR_MESSAGE("Unexpected Cluster ID. Expected 1 and found " + id + ".");
         return;
      }
      localCluster_.id = id;
      localCluster_.keyHash = row.get<std::string>("hash");
      localCluster_.setProtocol(row.get<std::string>("protocol"));
   });
   transaction.commit();

   return Success();
}

std::vector<Node> Config::nodes(const Node& priorityNode) const
{
   std::vector<Node> nodes;

   if (!priorityNode.empty())
      nodes.push_back(priorityNode);

   LOCK_MUTEX(mutex_)
   {
      BOOST_FOREACH(const Node& node, nodes_)
      {
         if (node != priorityNode)
            nodes.push_back(node);
      }
   }
   END_LOCK_MUTEX

   return nodes;
}


std::ostream& operator<<(std::ostream& os, const Config& config)
{
   os << "local-node = " << config.localNode().toString() << std::endl;
   os << "balancer = " << config.balancer() << std::endl;
   os << "balancer-script = " << config.balancerScript() << std::endl;
   os << "diagnostics = " << config.diagnostics() << std::endl;
   os << std::endl;

   os << "[nodes]" << std::endl;
   BOOST_FOREACH(const Node& node, config.nodes())
   {
      os << node.toString() << std::endl;
   }
   os << std::endl;

   os << "[ip-addresses]" << std::endl;
   BOOST_FOREACH(const std::string& ip, config.ipAddresses())
   {
      os << ip << std::endl;
   }
   os << std::endl;

   return os;
}

Config& config()
{
   static Config instance;
   return instance;
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
