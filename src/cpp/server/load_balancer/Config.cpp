/*
 * Config.cpp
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

#include <server/load_balancer/Config.hpp>

#include <iostream>
#include <set>
#include <chrono>

#include <boost/algorithm/string/predicate.hpp>
#include <boost/foreach.hpp>
#include <boost/format.hpp>
#include <boost/regex.hpp>

#include <core/Algorithm.hpp>
#include <core/http/URL.hpp>
#include <core/DateTime.hpp>
#include <core/DistributedEvents.hpp>
#include <core/FileSerializer.hpp>
#include <core/Log.hpp>
#include <core/PeriodicCommand.hpp>
#include <core/activation/Activation.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/Xdg.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerScheduler.hpp>
#include <server/positron/Positron.hpp>

#include <server_core/SecureKeyFile.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <server_core/ServerDatabase.hpp>
#include <server_core/ServerDatabaseOverlay.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/SafeConvert.hpp>
#include <shared_core/json/Json.hpp>

#include "CityHash.hpp"
#include "Common.hpp"
#include "LoadBalancerDb.hpp"
#include "NodeResolver.hpp"
#include "../ServerDistributedEvents.hpp"
#include "../ServerJobLauncher.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio { 
namespace server {
namespace load_balancer {

namespace errc {

enum errc_t
{
   Success = 0,
   InitError = 1
};

const std::string& lbCategory()
{
   static const std::string category = "load_balancer_error";
   return category;
}
} // namespace errc

namespace {

const std::string kConfigErrorDescription =
   "Load balancing requires nodes to be able to accurately update the database. "
   "Load balancing has not been configured.";

Error invalidLineError(const std::string& line, const ErrorLocation& location)
{
   std::string configPath =
       core::system::xdg::systemConfigFile(kLoadBalancerConfig)
           .getAbsolutePath();
   return systemError(boost::system::errc::protocol_error,
                      "Invalid line in " + configPath +
                          " config file: " + line +
                          "; Lines must either be section headers or a "
                          "value within a section.",
                      location);
}

} // anonymous namespace

void Config::updateNodes(const std::vector<Node>& newNodes)
{
   LOCK_MUTEX(mutex_)
   {
      nodes_ = newNodes;
      lastRefreshTime_ = std::chrono::steady_clock::now();
      pendingRefresh_ = false;
   }
   END_LOCK_MUTEX
}

Error Config::read(bool reloadingConfig)
{
   LOCK_MUTEX(mutex_)
   {
      // clear existing data
      if (!reloadingConfig)
      {
         cluster_ = Cluster();
         localNode_ = Node();
         nodes_.clear();
         balancerScript_ = FilePath();
         diagnostics_ = DiagnosticsNone;
      }

      // check for load balancer node config file
      FilePath configFile = core::system::xdg::findSystemConfigFile(
            "load balancing configuration", kLoadBalancerConfig);

      boost::shared_ptr<IConnection> dbConnection;
      Error dbError = verifyConnection(&dbConnection, "load balancer config read");
      if (dbError)
         return dbError;

      if (dbConnection->driver() != database::Driver::Postgresql)
      {
         return systemError(
           boost::system::errc::not_supported,
           "Load balancer configuration error: You must connect to a PostgreSQL "
           "database when load balancing is enabled. See https://docs.posit.co/ide/server-pro/admin/load_balancing/configuration.html "
           "for more information.",
           ERROR_LOCATION);
      }

      bool clusterExistsPriorToNode = clusterInitialized(dbConnection);
      bool clusterExistsPriorToNodeWithKeys = clusterExistsPriorToNode &&
                                              (!cluster_.secureCookieKey.empty() &&
                                               !cluster_.launcherPub.empty() &&
                                               !cluster_.launcherPem.empty());

      Error error;
      
      // this doesn't work for reload because launcher.pem and pub are owned by root and reload runs as rstudio-server
      if (!reloadingConfig)
      {
         // Querying for and updating the cluster is all performed in a single transaction with a lock
         // to prevent multiple nodes trying to update the cluster at the same time.
         // The lock is automatically released at the end of the transaction.
         Transaction transaction(dbConnection);
         Query query = dbConnection->query(lockClusterSQL());
         dbConnection->execute(query);

         error = initCluster(dbConnection);
         if (error)
         {
            error.addProperty("description", kConfigErrorDescription);
            return error;
         }
         readNodes(&nodes_, dbConnection);

         // If this node did not insert the cluster into the database, but will be the first node
         // Online, allow it to update the cluster's database table
         if (clusterExistsPriorToNode && !server::options().serverOffline())
         {
            auto it = std::find_if(nodes_.begin(),
                                   nodes_.end(),
                                   [](const Node& value)
                                   { return value.dbStatus == StatusCode::Online; });
            if (it == nodes_.end())
            {
               std::string launcherPub, launcherPem;
               loadLauncherKeys(&launcherPub, &launcherPem, dbConnection);
               Cluster cluster = resolveCluster(launcherPub, launcherPem,
                  getServerBoolOption(kSslEnabled), verifySslCerts_);
               updateCluster(cluster, dbConnection);
            }
         }
         transaction.commit();
      }

      std::string wwwHostName;
      bool hasConfig = configFile.exists();

      // determine the port we are listening on
      bool sslEnabled = getServerBoolOption(kSslEnabled);
      std::string wwwPort = server::options().wwwPort(sslEnabled);

      // read file
      std::vector<std::string> lines;
      if (hasConfig)
      {
         error = core::readStringVectorFromFile(configFile, &lines);
         if (error)
            return error;
      }

      // parse config settings
      std::string section;
      std::string balancer;
      std::string diagnostics;
      std::string connectionTimeout;
      std::string verifySslCerts;
      std::string launcherBalancingEnabled;
      std::string launcherBalancingCluster;
      std::string launcherLocalProxy;
      std::string deleteNodeOnExit;
      std::vector<Node> legacyNodes;
      for (const std::string& line: lines)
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

               if (section == "config")
               {
                  LOG_INFO_MESSAGE(
                      "[config] section title is no longer required in " +
                      configFile.getAbsolutePath());
               }
               else
               {
                  LOG_WARNING_MESSAGE("The current Load-Balancing configuration "
                                      "is no longer used. "
                                      "Please reference the Admin guide to update "
                                      "your configuration to avoid "
                                      "future errors.");
               }
            }
         }
         else if (section == "nodes")
         {
            // We will temporarily attempt to parse this in case it helps us
            // determine the node's hostname to prevent clients from having
            // lots of upgrade errors
            Node node = resolveNode(-1, cluster_, line);
            if (!node.empty())
            {
               legacyNodes.push_back(node);
            }
         }
         else if (section == "config" || section.empty())
         {
            boost::regex re("\\s*([\\w\\d\\-]+)\\s*=\\s*([\\w\\d\\-\\.\\:]+)");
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
               else if (name == kLauncherBalancingEnabled)
               {
                  launcherBalancingEnabled = matches[2];
               }
               else if (name == kLauncherBalancingCluster)
               {
                  launcherBalancingCluster = matches[2];
               }
               else if (name == kLauncherLocalProxy)
               {
                  launcherLocalProxy = matches[2];
               }
               else if (name == "timeout")
               {
                  connectionTimeout = matches[2];
               }
               else if (name == "verify-ssl-certs")
               {
                  verifySslCerts = matches[2];
               }
               else if (name == "www-host-name")
               {
                  wwwHostName = matches[2];
               }
               else if (name == "delete-node-on-exit")
               {
                  deleteNodeOnExit = matches[2];
               }
               else
               {
                  return systemError(
                      boost::system::errc::protocol_error,
                      "Unrecognized field: " + name + " in load_balancer file: " +
                         configFile.getAbsolutePath(),
                      ERROR_LOCATION);
               }
            }
            else
            {
               return invalidLineError(line, ERROR_LOCATION);
            }
         }
         else
         {
            return invalidLineError(line, ERROR_LOCATION);
         }
      }

      // If legacy [nodes] section exists in config file, attempt to parse
      // hostname from that. This code should eventually be removed.
      if (wwwHostName.empty() && !legacyNodes.empty() && !reloadingConfig)
      {
         // determine the local ip
         std::vector<core::system::posix::IpAddress> addresses;
         error = core::system::ipAddresses(&addresses);
         if (error)
            return error;
         BOOST_FOREACH (const core::system::posix::IpAddress address,
                        addresses)
         {
            // create a temporary "node" that represents this host
            Node localNode(address.Name, address.Address, wwwPort);

            // find the node in the cluster that corresponds to it, if we can
            auto clusterNode =
                std::find(legacyNodes.begin(), legacyNodes.end(), localNode);
            if (clusterNode != legacyNodes.end())
            {
               // note that we need to use the node we found in the cluster
               // (not the temporary node) since it will have the external
               // hostname
               wwwHostName = core::http::URL::formatHostPort(clusterNode->host, clusterNode->port);
               LOG_INFO_MESSAGE("Load balanced node name configured from legacy nodes list: " + wwwHostName);
               break;
            }
         }
      }
      else if (!wwwHostName.empty())
      {
         LOG_INFO_MESSAGE("Load balanced node name configured from wwwHostName: " + wwwHostName);
      }

      error = initLocalNode(wwwHostName, dbConnection);
      if (error)
      {
         error.addProperty("description", kConfigErrorDescription);
         return error;
      }

      // validate we are not exceeding the number of nodes allowed by our license
      if (clusterExistsPriorToNode &&
          !server::options().serverOffline() &&
          activation::nodes() < INT_MAX)
      {
         std::string localNodeId = localNode_.id;
         int nodesInCluster = std::count_if(nodes_.begin(), nodes_.end(),
            [localNodeId](const Node& node)
            {
               // A node is considered active is it has a status of Online and has checked in within
               // the last (4 x getNodeCheckinMinutes()) minutes
               if (node.id != localNodeId && node.dbStatus == StatusCode::Online)
               {
                  using namespace boost::posix_time;
                  ptime lastSeen = node.getLastSeenTime();
                  time_duration duration(second_clock::universal_time() - lastSeen);
                  if (duration < minutes(4 * server_core::database::overlay::getNodeCheckinMinutes()))
                     return true;
               }
               return false;
            });

         if (nodesInCluster >= activation::nodes())
         {
            updateNodeStatus(StatusCode::InvalidLicense, dbConnection);
            error = systemError(
               boost::system::errc::operation_not_permitted,
               "The number of nodes in the database (" + safe_convert::numberToString(nodes_.size()) +
               ") exceeds the maximum number of nodes allowed per license (" +
               safe_convert::numberToString(activation::nodes()) + ")." 
               " Please contact Posit Support to upgrade your license.",
               ERROR_LOCATION);
            return error;
         }
      }

      // do additional validation
      if (clusterExistsPriorToNodeWithKeys)
      {
         // validate our keys match
         error = validateSecureCookieKey(dbConnection);
         if (error)
            return error;  

         // Can't read launcher.pem/pub in reload mode as they may be owned by root
         if (!reloadingConfig)
         {
            error = validateLauncherKeys(dbConnection);
            if (error)
               return error;
         }
      }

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
                   "script  (" +
                       balancerScript_.getAbsolutePath() +
                       ") is "
                       "missing.",
                   ERROR_LOCATION);
            }
         }
         else
         {
            return systemError(
                boost::system::errc::invalid_argument,
                "Invalid value (" + balancer +
                    ") for balancer in " kLoadBalancerConfig
                    " (valid values are 'sessions', "
                    "'system-load', 'user-hash', or 'custom')",
                ERROR_LOCATION);
         }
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
                "Invalid value (" + diagnostics +
                    ") for diagnostics in " kLoadBalancerConfig
                    " (valid values are 'stderr' and 'tmp')",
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

      launcherBalancingEnabled_ = (launcherBalancingEnabled != "0");
      launcherBalancingCluster_ = launcherBalancingCluster;

      if (launcherLocalProxy.empty())
         launcherLocalProxy_ = launcherBalancingEnabled_;
      else
         launcherLocalProxy_ = (launcherLocalProxy != "0");

      if (deleteNodeOnExit.empty())
         deleteNodeOnExit_ = false;
      else
         deleteNodeOnExit_ = (deleteNodeOnExit != "0");

      if (localNode_.dbStatus == StatusCode::Starting)
      {
         if (server::options().serverOffline())
         {
            error = updateNodeStatus(StatusCode::Offline, dbConnection);
         }
         else
         {
            if (!reloadingConfig)
            {
               error = validatePositronVersion(dbConnection);
               if (error)
               {
                  error.addProperty("description", kConfigErrorDescription);
                  return error;
               }
            }

            error = updateNodeStatus(StatusCode::Online, dbConnection);

            // schedule regular update to database to update Last Seen field
            if (!reloadingConfig)
            {
               std::string nodeId = localNode_.id;
               scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(new PeriodicCommand(
                  boost::posix_time::minutes(server_core::database::overlay::getNodeCheckinMinutes()),
                  [nodeId]()
                  {
                     boost::shared_ptr<IConnection> nodeDbConnection;
                     Error dbError = verifyConnection(&nodeDbConnection, "update node last seen time");
                     if (dbError)
                     {
                        LOG_ERROR(dbError);
                     }
                     else
                     {
                        Error error = updateNodeLastSeenDb(nodeId, nodeDbConnection);
                        if (error)
                           LOG_ERROR(error);
                        else
                           LOG_DEBUG_MESSAGE("Updated last seen time in DB for load balanced node");
                     }
                     return true;
                  }
               )));
            }
         }
         if (error)
         {
            error.addProperty("description", kConfigErrorDescription);
            return error;
         }
      }
   }
   END_LOCK_MUTEX

   // read nodes again to get our latest updates
   std::vector<Node> newNodes;
   rereadNodes(&newNodes);
   updateNodes(newNodes);

   return Success();
}

Error Config::updateNodeStatus(const DbNodeStatus& status, boost::shared_ptr<IConnection> dbConnection)
{
   localNode_.dbStatus = status;
   Error error = execAndProcessQuery(dbConnection, updateNodeStatusSQL(&localNode_));
   if (error)
   {
      error.addProperty("description", "Could not update node status to " +
                        localNode_.getDbStatus() + ". Database may contain inaccurate status.");
      return error;
   }

   return Success();
}

void Config::readNodeUpdate(const Node& node)
{
   bool nodeJoined = false;
   bool nodeUpdated = false;
   LOCK_MUTEX(mutex_)
   {
      auto it = std::find_if(nodes_.begin(), nodes_.end(), [node](const Node& value)
      {
         return value.id == node.id;
      });
      if (it == nodes_.end())
      {
         // If the node is going to be deleted and we didn't already know about it, do nothing
         if (node.dbStatus != StatusCode::Deleting)
         {
            nodeJoined = true;
            nodes_.push_back(node);
         }
      }
      else
      {
         nodeUpdated = true;
         if (node.dbStatus == StatusCode::Deleting)
            nodes_.erase(it);
         else
            *it = node;
      }
   }
   END_LOCK_MUTEX

   // Do logs outside of the mutex
   if (nodeJoined)
      LOG_INFO_MESSAGE("Received Distributed Event that node " + node.id +
                       " has joined the cluster with the status " + node.getDbStatus() + ".");
   if (nodeUpdated)
      LOG_INFO_MESSAGE("Received Distributed Event that node " + node.id +
                       " has been updated with the status " + node.getDbStatus() + ".");
}

Cluster Config::cluster() const
{
   Cluster cluster;
   LOCK_MUTEX(mutex_) { cluster = cluster_; }
   END_LOCK_MUTEX

   return cluster;
}

Node Config::localNode() const
{
   Node localNode;
   LOCK_MUTEX(mutex_) { localNode = localNode_; }
   END_LOCK_MUTEX

   return localNode;
}

Error Config::resetCluster()
{
   LOCK_MUTEX(mutex_)
   {
      cluster_ = Cluster();
      boost::shared_ptr<IConnection> dbConnection;
      Error error = verifyConnection(&dbConnection, "resetCluster failed");
      if (error)
         return error;
      error = updateClusterDb(cluster_, dbConnection);
      if (error)
         return error;
   }
   END_LOCK_MUTEX

   return Success();
}

Error Config::deleteNode(const std::string& id, Node* pNode)
{
   Error error;
   // reread nodes from database to ensure we have the most up to date data
   std::vector<Node> newNodes;
   rereadNodes(&newNodes);
   updateNodes(newNodes);

   LOCK_MUTEX(mutex_)
   {
      auto node = std::find_if(nodes_.begin(), nodes_.end(), [id](const Node& value)
      {
         return value.id == id;
      });
      if (node != nodes_.end())
      {
         node->dbStatus = StatusCode::Deleting;
         *pNode = *node;
   
         boost::shared_ptr<IConnection> dbConnection;
         error = verifyConnection(&dbConnection, "delete node failed");
         if (error)
            return error;
         error = execAndProcessQuery(dbConnection, updateNodeStatusSQL(&*node));
         if (error)
         {
            error.addProperty("description", "Could not prepare node for deletion.");
            error.addProperty("nodeId", node->id);
         }
         else
         {
            error = deleteNodeDb(node->id, dbConnection);
            nodes_.erase(node);
         }
      }
      else
      {
         error = Error(boost::system::errc::invalid_argument,
                       "A node with ID " + id + " was not found in the database. "
                       "Run `rstudio-server list-nodes` to view the current nodes in the database.",
                       ERROR_LOCATION);
      }
   }
   END_LOCK_MUTEX
   return error;
}

Error Config::validatePositronVersion(boost::shared_ptr<IConnection> dbConnection)
{
   if (!server::positron::options().enabled() || !server::positron::validInstallation())
      return Success();

   const auto localVersion = server::positron::positronVersion().toStr();
   LOG_INFO_MESSAGE("Detected installed Positron version " + localVersion +
      " for load-balancer version validation");

   // The cluster's positron version was set during initCluster/updateCluster
   // in the first transaction, the same way keys are handled.
   if (cluster_.positronVersion == localVersion)
      return Success();

   std::string mismatchMsg = "Positron version mismatch, expected " +
      cluster_.positronVersion + ", found " + localVersion;
   Error error = updateNodeStatus(
      DbNodeStatus(StatusCode::Offline, mismatchMsg),
      dbConnection);
   if (error)
      LOG_ERROR(error);

   return systemError(boost::system::errc::protocol_error,
      mismatchMsg +
      ". All nodes in the cluster must run the same Positron version. "
      "Stop all nodes, upgrade Positron on each node, then restart the cluster.",
      ERROR_LOCATION);
}

// public wrapper function for safely updating the node's status to offline
void Config::stopLocalNode()
{
   // Declare dbConnection in a new block so it's freed before updateNodeStatus gets another one
   boost::shared_ptr<IConnection> dbConnection;

   Node localNode = config().localNode();
   Error error = verifyConnection(&dbConnection, "Failed to stop local node in database");
   if (error)
   {
      LOG_ERROR(error);
   }
   // only set status to offline if we are online,
   // otherwise we want error message to remain in the status
   else
   {
      if (deleteNodeOnExit_)
      {
         if (!localNode.empty())
         {
            Error delError = deleteNodeDb(localNode.id, dbConnection);
            if (delError) 
            {
               error.addProperty("op","delete-node-on-exit");
               LOG_ERROR(delError);
            }
            else
               LOG_DEBUG_MESSAGE("Deleted node: " + localNode.id + " on server exit");
         }
      }
      else if (localNode.dbStatus == StatusCode::Starting ||
               localNode.dbStatus == StatusCode::Online)
         updateNodeStatus(StatusCode::Offline, dbConnection);
   }
}

std::set<std::string> Config::ipAddresses() const
{
   std::set<std::string> ipAddresses;
   LOCK_MUTEX(mutex_)
   {
      for (const Node& node: nodes_)
      {
         ipAddresses.insert(node.ip);
      }
   }
   END_LOCK_MUTEX

   return ipAddresses;
}

std::set<std::string> Config::hosts() const
{
   std::set<std::string> hosts;
   LOCK_MUTEX(mutex_)
   {
      for (const Node& node: nodes_)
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

std::string Config::balancerName() const
{
   switch(balancer())
   {
      case BalancerSessions:
         return "sessions";

      case BalancerLoad:
         return "system-load";
         break;

      case BalancerHashed:
         return "user-hash";

      case BalancerCustom:
         return "custom";
   }
   return "unknown";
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

bool Config::launcherBalancingEnabled() const
{
   bool launcherBalancingEnabled = false;

   LOCK_MUTEX(mutex_)
   {
      launcherBalancingEnabled = launcherBalancingEnabled_;
   }
   END_LOCK_MUTEX

   return launcherBalancingEnabled;
}

std::string Config::launcherBalancingCluster() const
{
   std::string launcherBalancingCluster;

   LOCK_MUTEX(mutex_)
   {
      launcherBalancingCluster = launcherBalancingCluster_;
   }
   END_LOCK_MUTEX

   return launcherBalancingCluster;
}

bool Config::launcherLocalProxy() const
{
   bool launcherLocalProxy = false;

   LOCK_MUTEX(mutex_)
   {
      launcherLocalProxy = launcherLocalProxy_;
   }
   END_LOCK_MUTEX

   return launcherLocalProxy;
}

Error Config::updateInvalidCookieKey(boost::shared_ptr<IConnection> dbConnection)
{
   Error error = updateNodeStatus(StatusCode::CookieInvalidHash, dbConnection);
   if (error)
      LOG_ERROR(error);

   // Issue a special warning when we're using an env var instead of a file for the key.
   if (!system::getenv(http::secure_cookie::kSecureCookieKeyEnvVar).empty())
   {
      LOG_WARNING_MESSAGE("The key in this node's " +
                          std::string(http::secure_cookie::kSecureCookieKeyEnvVar) +
                          " environment variable does not match the cluster's "
                          "key stored in the database. To remove this warning, "
                          "first validate that the environment variable is the "
                          "same on each node in the cluster and then run "
                          "rstudio-server reset-cluster on one of the nodes.");
      return Success();
   }

   LOG_WARNING_MESSAGE("This node's: " + http::secure_cookie::getKeyFileUsed() + " does not match the cluster's key stored in the database. "
                "This may indicate that the value in the file was changed. To remove this warning, first validate that the " + 
                http::secure_cookie::getKeyFileUsed() + " file has the same value on each node in the cluster and then run "
                "rstudio-server reset-cluster on one of the nodes.");
   return Success();
}

Error Config::validateSecureCookieKey(boost::shared_ptr<IConnection> dbConnection)
{
   uint64 hash = CityHash64(http::secure_cookie::getKey().data(),
                            http::secure_cookie::getKey().length());
                           
   if (std::to_string(hash) != cluster_.keyHash)
   {
      return updateInvalidCookieKey(dbConnection);
   }
   return Success();
}

Error Config::loadLauncherKeys(std::string* pPublicKeyString, std::string* pPrivateKeyString,
                               boost::shared_ptr<IConnection> dbConnection)
{
   std::string publicKeyPath, privateKeyPath;
   return loadLauncherKeys(pPublicKeyString, pPrivateKeyString, &publicKeyPath, &privateKeyPath, dbConnection);
}

Error Config::loadLauncherKeys(std::string* pPublicKeyString, std::string* pPrivateKeyString,
   std::string* pPublicKeyPath, std::string* pPrivateKeyPath,
   boost::shared_ptr<IConnection> dbConnection)
{
   if (!job_launcher::launcherSessionsEnabled(false))
      return Success();

   // creation and validation of these keys occurred in the launcher's initialization
   FilePath privateKey = core::system::xdg::findSystemConfigFile(
      "launcher private key", "launcher.pem");
   FilePath publicKey = core::system::xdg::findSystemConfigFile(
      "launcher public key", "launcher.pub");
   
   Error error = key_file::readSecureKeyFile(publicKey, pPublicKeyString);
   if (error)
   {
      updateNodeStatus(StatusCode::LauncherKeyReadError, dbConnection);
      return error;
   }

   error = key_file::readSecureKeyFile(privateKey, pPrivateKeyString);
   if (error)
   {
      updateNodeStatus(StatusCode::LauncherKeyReadError, dbConnection);
      return error;
   }

   *pPublicKeyPath = publicKey.getAbsolutePath();
   *pPrivateKeyPath = privateKey.getAbsolutePath();

   return Success();
}

Error Config::validateLauncherKeys(boost::shared_ptr<IConnection> dbConnection)
{
   if (!job_launcher::launcherSessionsEnabled(false))
      return Success();

   std::string publicKeyString, privateKeyString;
   std::string publicKeyPath, privateKeyPath;
   Error error = loadLauncherKeys(&publicKeyString, &privateKeyString,
                                  &publicKeyPath, &privateKeyPath, dbConnection);
   if (error)
      return error;

   if (publicKeyString != cluster_.launcherPub || privateKeyString != cluster_.launcherPem)
   {
      error = updateNodeStatus(StatusCode::LauncherKeyInvalid, dbConnection);
      if (error)
         LOG_ERROR(error);
      return systemError(
         boost::system::errc::protocol_error,
         "The launcher's public and private keys do not match the keys in the database. "
            "Manually remove the keys from " + publicKeyPath + " and " + privateKeyPath +
            " or remove the keys from the database to reset the keys for all nodes.",
         ERROR_LOCATION);
   }
   return Success();
}

Error Config::initCluster(boost::shared_ptr<IConnection> dbConnection)
{
   std::string launcherPub, launcherPem;
   loadLauncherKeys(&launcherPub, &launcherPem, dbConnection);
   if (!clusterInitialized(dbConnection))
   {
      cluster_ =
          resolveCluster(launcherPub, launcherPem, getServerBoolOption(kSslEnabled),
             verifySslCerts_);

      Error error = execAndProcessQuery(dbConnection, insertClusterSQL(cluster_));
      if (error)
      {
         error.addProperty("description", "Could not insert cluster table");
         return error;
      }
   }
   // if the cluster is defined, but not configured assume we are doing a reset
   else if (cluster_.keyHash.empty() || cluster_.protocol == ClusterProtocol::Undefined)
   {
      Cluster cluster = resolveCluster(launcherPub, launcherPem, getServerBoolOption(kSslEnabled),
         verifySslCerts_);
      updateCluster(cluster, dbConnection);
   }
   // if the cluster is defined but missing a key, assume we're doing an upgrade
   // and insert the missing keys
   else
   {
      bool launcherKeyRequired = job_launcher::launcherSessionsEnabled(false);
      if (cluster_.secureCookieKey.empty() || (launcherKeyRequired && cluster_.launcherPem.empty()))
      {
         Cluster cluster = resolveCluster(launcherPub, launcherPem,
            getServerBoolOption(kSslEnabled), verifySslCerts_);
         loadLauncherKeys(&cluster.launcherPub, &cluster.launcherPem, dbConnection);
         if (cluster.keyHash == cluster_.keyHash)
         {
            upgradeCluster(cluster, dbConnection);
         }
         else
         {
            return updateInvalidCookieKey(dbConnection);
         }
      }
   }

   return Success();
}

bool Config::clusterInitialized(boost::shared_ptr<IConnection> dbConnection)
{
   if (!cluster_.empty())
      return true;

   Error error = readCluster(&cluster_, dbConnection);
   if (error)
   {
      error.addProperty("description",
                        "Could not verify cluster is initialized");
      LOG_ERROR(error);
   }

   return !cluster_.empty();
}

Error Config::updateCluster(const Cluster& cluster, boost::shared_ptr<database::IConnection> dbConnection)
{
   if (clusterInitialized(dbConnection))
   {
      if (cluster_.keyHash != cluster.keyHash ||
          cluster_.secureCookieKey != cluster.secureCookieKey ||
          cluster_.launcherPem != cluster.launcherPem ||
          cluster_.launcherPub != cluster.launcherPub ||
          cluster_.protocol != cluster.protocol ||
          cluster_.protocol == ClusterProtocol::Undefined ||
          cluster_.positronVersion != cluster.positronVersion)
      {
         cluster_ = cluster;
         Error error = updateClusterDb(cluster_, dbConnection);
         if (error)
            return error;
      }
   }
   return Success();
}

// on upgrade from versions prior to 2023.09.0, we need to insert the keys into the cluster table
Error Config::upgradeCluster(const Cluster& cluster, boost::shared_ptr<database::IConnection> dbConnection)
{
   if (clusterInitialized(dbConnection))
   {
      Error error = upgradeClusterDb(cluster, dbConnection);
      if (error)
         return error;
      return Success();
   }
   return systemError(
      boost::system::errc::invalid_argument,
      "Attempted to upgrade cluster, but cluster does not exist.",
      ERROR_LOCATION);
}

Error Config::initLocalNode(const std::string& wwwHostName, boost::shared_ptr<IConnection> dbConnection)
{
   if (!localNodeInitialized(wwwHostName, dbConnection))
   {
      if (!clusterInitialized(dbConnection))
      {
         return (Error(errc::lbCategory(),
                       errc::InitError,
                       "Cluster must be initiated before node.",
                       ERROR_LOCATION));
      }

      localNode_ =
          resolveNode(getNextId(nodes_), cluster_, wwwHostName);
      Error error = execAndProcessQuery(dbConnection, insertNodeSQL(localNode_));
      if (error)
      {
         error.addProperty("description", "Could not insert node " + localNode_.id + " into database.");
         return error;
      }

      // If the node's status is not 'Starting' after resolving the node, return an error
      // and do not bring the node up. A more detailed message was already logged when
      // the status changed.
      if (localNode_.dbStatus != StatusCode::Starting)
      {
         return systemError(boost::system::errc::bad_address,
                            "Node failed to start with status: " + localNode_.getDbStatus(),
                            ERROR_LOCATION);

      }
   }
   else
   {
      Error error;
      if (!server::options().serverOffline())
         error = updateNodeStatus(StatusCode::Starting, dbConnection);
      else // update status, just in case 
         error = updateNodeStatus(StatusCode::Offline, dbConnection);

      if (error)
         return error;

      std::string originalIp = localNode_.ip;
      error = resolveIp(&localNode_, "resolving local node's load balanced info");

      if (error)
      {
         // if resolveIp returned an error without updating the status on the node,
         // update it to reflect a generic resolve failure
         if (localNode_.dbStatus == StatusCode::Starting)
            localNode_.dbStatus = StatusCode::FailedToResolve;
         updateNodeStatus(localNode_.dbStatus, dbConnection);
         return error;
      }

      if (originalIp != localNode_.ip)
      {
         Error error = execAndProcessQuery(dbConnection, updateNodeIp(&localNode_));
         if (error)
         {
            // We only log the error message here instead of returning it so the server will still
            // come online. This node will pass its correct IP to any servers already Online. 
            error.addProperty("description",
                              "Could not update IP address for node " + localNode_.id +
                              " from " + originalIp + " to " + localNode_.ip);
            LOG_ERROR(error);
         }
      }
   }

   return Success();
}

bool Config::localNodeInitialized(const std::string& wwwHostName, boost::shared_ptr<IConnection> dbConnection)
{
   if (!localNode_.empty())
      return true;

   Node node = resolveNode(-1, cluster_, wwwHostName);
   std::vector<Node> nodes;
   Error error = readNodes(node.host, node.port, &nodes, dbConnection);
   if (error)
   {
      error.addProperty("description", "Could not verify node is initialized");
      LOG_ERROR(error);
   }
   if (!nodes.empty())
   {
      localNode_ = *nodes.begin();
      if (nodes.size() > 1)
      {
         LOG_WARNING_MESSAGE("Attempted to read node with with address " +
                             core::http::URL::formatHostPort(node.host, node.port) +
                             ", and found multiple nodes in database. Using first node ID " +
                             localNode_.id);
      }
   }

   return !localNode_.empty();
}

bool Config::startNodesRefresh()
{
   LOCK_MUTEX(mutex_)
   {
      std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
      if (pendingRefresh_)
      {
         // Give up on the last refresh if it has taken too long
         if (now - pendingStartTime_ > std::chrono::seconds(30))
         {
            LOG_WARNING_MESSAGE("Retrying load balancer online nodes refresh after 30 seconds");
            pendingStartTime_ = now;
            return true;
         }
      }
      else if (now - lastRefreshTime_ > std::chrono::milliseconds(1000))
      {
         pendingStartTime_ = now;
         pendingRefresh_ = true;
         return true;
      }
   }
   END_LOCK_MUTEX
   return false;
}

std::vector<Node> Config::onlineNodes(bool excludeMissedCheckIn, const Node& priorityNode)
{
   std::vector<Node> nodes;

   if (!priorityNode.empty())
      nodes.push_back(priorityNode);

   if (startNodesRefresh())
   {
      LOG_DEBUG_MESSAGE("Refreshing online nodes from database");
      std::vector<Node> newNodes;
      rereadNodes(&newNodes);
      updateNodes(newNodes);
   }

   LOCK_MUTEX(mutex_)
   {
      for (const Node& node: nodes_)
      {
         if (node.dbStatus == StatusCode::Online)
         {
            if (excludeMissedCheckIn)
            {
               using namespace boost::posix_time;
               ptime utcTime;
               if (date_time::parseUtcTimeFromFormatString(node.lastSeen, date_time::kIso8601Format, &utcTime))
               {
                  time_duration duration(second_clock::universal_time() - utcTime);
                  if (duration > minutes(2 * server_core::database::overlay::getNodeCheckinMinutes()))
                     continue;
               }
               else
               {
                  LOG_WARNING_MESSAGE("Failed to parse Last Seen time '" + node.lastSeen +
                                      "' for node " + node.id + " from database. ");
                  continue;
               }
            }
            nodes.push_back(node);
         }
      }
   }
   END_LOCK_MUTEX

   // protect against unexpected database issue where all nodes are missing their check in
   if (excludeMissedCheckIn && nodes.empty())
   {
      LOG_DEBUG_MESSAGE("Retrying onlineNodes due to empty node list");
      nodes = onlineNodes(false, priorityNode);
   }

   return nodes;
}

std::vector<Node> Config::nodes(const Node& priorityNode) const
{
   std::vector<Node> nodes;

   if (!priorityNode.empty())
      nodes.push_back(priorityNode);

   LOCK_MUTEX(mutex_)
   {
      for (const Node& node: nodes_)
      {
         if (node != priorityNode)
            nodes.push_back(node);
      }
   }
   END_LOCK_MUTEX

   return nodes;
}

Error Config::rereadNodes(std::vector<Node>* pNodes)
{
   LOG_DEBUG_MESSAGE("Start query for load balanced nodes from db");
   std::string nodesStr;
   std::vector<Node> newNodes;
   boost::shared_ptr<IConnection> dbConnection;
   Error error = verifyConnection(&dbConnection, "failed to refresh balanced nodes from database");
   if (error)
      return error;
   error = readNodes(&newNodes, dbConnection);
   if (error)
      return error;
   bool first = true;
   std::string nodeStr;
   for (const Node& node : newNodes)
   {
      if (!first) nodeStr += ", ";
      first = false;
      nodeStr += node.toDebugString();
   }
   *pNodes = newNodes;
   LOG_DEBUG_MESSAGE("Result load balanced nodes: " + nodeStr);

   return Success();
}

/*
 * Determine whether to use a node specified in the session-route-cookie, host_node query param and
 * whether to send the node distributed events.
 * Since the main downside of trusting a node is an error in the logs, return 'true' with some grace time
 * in case the database is temporarily down. But if a node has not checked in for a while, it's gone no matter what
 * it's status in the db. It might refer to a k8s pod that has been stopped and so that node will never
 * return and might refer to an invalid ip-address.
 */
bool Config::isValidNode(const std::string& hostAndPort, const std::string& opName) const
{
   std::size_t cpos = hostAndPort.find(':');
   std::string hostName;
   if (cpos != std::string::npos && hostAndPort.size() > cpos + 1)
   {
      hostName = hostAndPort.substr(0, cpos);
   }
   else
      hostName = hostAndPort;

   LOCK_MUTEX(mutex_)
   {
      BOOST_FOREACH(const Node& node, nodes_)
      {
         if (node.host == hostName)
         {
            if (node == localNode_)
               return true;

            using namespace boost::posix_time;

            ptime lastSeenTime = node.getLastSeenTime();
            if (lastSeenTime == not_a_date_time)
            {
               LOG_ERROR_MESSAGE("Load balanced node with missing last seen time: " + node.toDebugString() + " for: " + opName);
            }
            else
            {
               time_duration timeSinceSeen(second_clock::universal_time() - lastSeenTime);
               // The node should have checked in within 20m and so probably has crashed or stopped - doesn't matter what state
               if (timeSinceSeen > minutes(4 * server_core::database::overlay::getNodeCheckinMinutes()))
               {
                  LOG_DEBUG_MESSAGE("Ignoring stale load balanced node: " + node.toDebugString() + " for: " + opName);
                  return false;
               }

               // node recently shutdown so try it just in case rworkspaces/rsession is still running
               if (node.dbStatus == StatusCode::Offline && timeSinceSeen < minutes(server_core::database::overlay::getNodeCheckinMinutes()))
               {
                  LOG_DEBUG_MESSAGE("Trying recently offline node: " + node.toDebugString() + " for: " + opName);
                  return true;
               }
            }

            if (node.dbStatus == StatusCode::Online)
               return true;

            LOG_DEBUG_MESSAGE("Ignoring invalid route-cookie for node: " + node.toDebugString() + " for: " + opName);

            return false;
         }
      }
   }
   END_LOCK_MUTEX

   LOG_DEBUG_MESSAGE("Ignoring invalid route-cookie for node not in the cluster: " + hostAndPort + " for: " + opName);

   return false;
}

const std::string Config::debugNodeList() const
{
   std::string result;
   bool first = true;
   LOCK_MUTEX(mutex_)
   {
      for(const Node& node : nodes_)
      {
         if (!first) result += ", ";
         first = false;
         result += node.toDebugString();
      }
   }
   END_LOCK_MUTEX
   return result;
}

bool Config::findNodeForJobEndpoint(const session_proxy::overlay::SessionJobInfo& jobInfo, Node* pNode)
{
   bool found = false;

   LOCK_MUTEX(mutex_)
   {
      for(const Node& node : nodes_)
      {
         for (rstudio::job_launcher::client::SessionEndpoint endpoint : jobInfo.endpoints)
         {
            if (node.host == endpoint.host || node.ip == endpoint.host)
            {
               *pNode = node;
               found = true;
               // prefer the local node if there is more than one in the list with the same host
               if (node == localNode_)
                  return true;
            }
         }
      }
   }
   END_LOCK_MUTEX

   return found;
}

bool Config::findNodeForHost(const std::string& host, Node* pNode)
{
   bool found = false;

   LOCK_MUTEX(mutex_)
   {
      for(const Node& node : nodes_)
      {
         if (node.host == host || node.ip == host)
         {
            *pNode = node;
            found = true;
            // prefer the local node if there is more than one in the list with the same host
            if (node == localNode_)
               return true;
         }
      }
   }
   END_LOCK_MUTEX

   return found;
}


std::ostream& operator<<(std::ostream& os, const Config& config)
{
   os << "local-node = " << config.localNode().toString() << std::endl;
   os << "balancer = " << config.balancer() << std::endl;
   os << "balancer-script = " << config.balancerScript() << std::endl;
   os << "diagnostics = " << config.diagnostics() << std::endl;
   os << std::endl;

   os << "[nodes]" << std::endl;
   for (const Node& node: config.nodes())
   {
      os << node.toString() << std::endl;
   }
   os << std::endl;

   os << "[ip-addresses]" << std::endl;
   for (const std::string& ip: config.ipAddresses())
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
