/*
 * Config.hpp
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

#ifndef SERVER_LOAD_BALANCER_CONFIG_HPP
#define SERVER_LOAD_BALANCER_CONFIG_HPP

#include <string>
#include <vector>
#include <set>
#include <iosfwd>

#include <boost/utility.hpp>

#include <core/Thread.hpp>
#include <shared_core/FilePath.hpp>
#include <server_core/SecureDictionary.hpp>
#include <server_core/ServerDatabase.hpp>
#include <server/session/ServerSessionProxyOverlay.hpp>

#include <server/load_balancer/Node.hpp>

#define kLoadBalancerConfig       "load-balancer"
#define kLauncherBalancingEnabled "launcher-balancing-enabled"
#define kLauncherBalancingCluster "launcher-balancing-cluster"
#define kLauncherLocalProxy       "launcher-local-proxy"

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace load_balancer {

enum Balancer
{
   BalancerSessions,
   BalancerLoad,
   BalancerHashed,
   BalancerCustom
};

enum Diagnostics
{
   DiagnosticsNone,
   DiagnosticsStderr,
   DiagnosticsTmp
};

class Config : boost::noncopyable
{
private:
   // singleton
   Config() : balancer_(BalancerSessions) {}
   friend Config& config();

public:
   core::Error read(bool reloadingConfig);
   void readNodeUpdate(const Node& node);

   bool isActive() const
   {
      return !localNode().empty();
   }

   Cluster cluster() const;
   Node localNode() const;

   void stopLocalNode();
   core::Error deleteNode(const std::string& id, Node* pNode = nullptr);
   core::Error resetCluster();

   std::vector<Node> onlineNodes(bool excludeMissedCheckIn, const Node& priorityNode = Node());
   std::vector<Node> nodes(const Node& priorityNode = Node()) const;

   Error rereadNodes(std::vector<Node>* pNodes);

   std::set<std::string> ipAddresses() const;

   std::set<std::string> hosts() const;

   Balancer balancer() const;

   std::string balancerName() const;

   core::FilePath balancerScript() const;

   Diagnostics diagnostics() const;

   boost::posix_time::time_duration connectionTimeout() const;

   boost::posix_time::time_duration dbConnectionTimeout() const;

   bool verifySslCerts() const;

   bool launcherBalancingEnabled() const;

   std::string launcherBalancingCluster() const;

   bool launcherLocalProxy() const;

   bool deleteNodeOnExit() const;

   bool isValidNode(const std::string& hostName, const std::string& opName) const;

   const std::string debugNodeList() const;

   bool findNodeForJobEndpoint(const session_proxy::overlay::SessionJobInfo& jobInfo, Node* pNode);

   bool findNodeForHost(const std::string& host, Node* pNode);

private:
   core::Error updateInvalidCookieKey(boost::shared_ptr<database::IConnection> dbConnection);
   core::Error validateSecureCookieKey(boost::shared_ptr<database::IConnection> dbConnection);
   core::Error loadLauncherKeys(std::string* pPublicKeyString,
                                std::string* pPrivateKeyString,
                                boost::shared_ptr<database::IConnection> dbConnection);
   core::Error loadLauncherKeys(std::string* pPublicKeyString,
                                std::string* pPrivateKeyString,
                                std::string* pPublicKeyPath,
                                std::string* pPrivateKeyPath,
                                boost::shared_ptr<database::IConnection> dbConnection);
   core::Error validateLauncherKeys(boost::shared_ptr<database::IConnection> dbConnection);
   core::Error validatePositronVersion(boost::shared_ptr<database::IConnection> dbConnection);
   core::Error initCluster(boost::shared_ptr<database::IConnection> dbConnection);
   bool clusterInitialized(boost::shared_ptr<database::IConnection> dbConnection);
   core::Error updateCluster(const Cluster& cluster, boost::shared_ptr<database::IConnection> dbConnection);
   core::Error upgradeCluster(const Cluster& cluster, boost::shared_ptr<database::IConnection> dbConnection);

   core::Error
   initLocalNode(const std::string& wwwHostName,
                 boost::shared_ptr<database::IConnection> dbConnection);
   bool localNodeInitialized(const std::string& wwwHostName, boost::shared_ptr<database::IConnection> dbConnection);
   core::Error updateNodeStatus(const DbNodeStatus& status,
                                boost::shared_ptr<database::IConnection> dbConnection);
   bool startNodesRefresh();
   void updateNodes(const std::vector<Node>& newNodes);

   mutable boost::mutex mutex_;
   Cluster cluster_;
   Node localNode_;
   std::vector<Node> nodes_;
   std::chrono::steady_clock::time_point lastRefreshTime_;
   std::chrono::steady_clock::time_point pendingStartTime_;
   bool pendingRefresh_;
   Balancer balancer_;
   core::FilePath balancerScript_;
   Diagnostics diagnostics_;
   boost::posix_time::time_duration connectionTimeout_;
   boost::posix_time::time_duration dbConnectionTimeout_;
   bool verifySslCerts_;
   bool launcherBalancingEnabled_;
   std::string launcherBalancingCluster_;
   bool launcherLocalProxy_;
   bool deleteNodeOnExit_ = false;
};

std::ostream& operator<<(std::ostream& os, const Config& config);

Config& config();

} // namespace load_balancer
} // namespace server
} // namespace rstudio

#endif // SERVER_LOAD_BALANCER_CONFIG_HPP

