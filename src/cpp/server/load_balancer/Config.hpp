/*
 * Config.hpp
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

#ifndef SERVER_LOAD_BALANCER_CONFIG_HPP
#define SERVER_LOAD_BALANCER_CONFIG_HPP

#include <string>
#include <vector>
#include <set>
#include <iosfwd>

#include <boost/utility.hpp>

#include <core/Thread.hpp>
#include <shared_core/FilePath.hpp>
#include <server_core/ServerDatabase.hpp>

#include "Node.hpp"

#define kLoadBalancerConfig "load-balancer"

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

enum ClusterProtocol
{
   Http,
   Https,
   HttpsNoVerify
};

enum DbNodeStatus
{
   Offline,
   Starting,
   Online
};

struct Cluster
{
   std::string id;
   std::string keyHash;
   ClusterProtocol protocol;
};

struct DbNode
{
   std::string id_;
   std::string clusterId_;
   std::string host_;
   std::string port_;
   std::string lastSeen_;
   DbNodeStatus status_;
};

class Config : boost::noncopyable
{
private:
  
  //typedef std::map<std::string,std::vector<Cluster>> ClustersById;

   // singleton
   Config() : balancer_(BalancerSessions) {}
   friend Config& config();

public:
   core::Error initCluster();
   core::Error initLocalNode();
   core::Error read();

   bool isActive() const
   {
      return !localNode().empty();
   }

   Node localNode() const;

   std::vector<Node> nodes(const Node& priorityNode = Node()) const;

   std::set<std::string> ipAddresses() const;

   std::set<std::string> hosts() const;

   Balancer balancer() const;

   core::FilePath balancerScript() const;

   Diagnostics diagnostics() const;

   boost::posix_time::time_duration connectionTimeout() const;

   bool verifySslCerts() const;

   bool clusterInitialized();
   core::Error queryForCluster(Cluster* pCluster);

   bool localNodeInitialized(DbNode* pNode);
   core::Error readNode(const std::string& host, DbNode* pNode);

private:
   mutable boost::mutex mutex_;
   Node localNode_;
   std::vector<Node> nodes_;
   std::set<std::string> ipAddresses_;
   Balancer balancer_;
   core::FilePath balancerScript_;
   Diagnostics diagnostics_;
   boost::posix_time::time_duration connectionTimeout_;
   bool verifySslCerts_;
   bool clusterInitialized_;
   bool localNodeInitialized_;
};

std::ostream& operator<<(std::ostream& os, const Config& config);

Config& config();

} // namespace load_balancer
} // namespace server
} // namespace rstudio

#endif // SERVER_LOAD_BALANCER_CONFIG_HPP

