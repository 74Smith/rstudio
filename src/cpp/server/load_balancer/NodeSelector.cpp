/*
 * NodeSelector.cpp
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

#include "NodeSelector.hpp"

#include <limits>

#include <boost/foreach.hpp>
#include <boost/algorithm/string/join.hpp>
#include <boost/algorithm/string/trim.hpp>

#include <shared_core/Error.hpp>
#include <core/Thread.hpp>
#include <core/DateTime.hpp>
#include <shared_core/SafeConvert.hpp>

#include <core/system/Process.hpp>
#include <core/system/Environment.hpp>

#include <server/ServerProcessSupervisor.hpp>

#include "CityHash.hpp"

#include <server/load_balancer/Config.hpp>
#include "Common.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace load_balancer {

namespace {

// maintain a cache of node selections. we do this not because node selections
// are expensive but rather as a defense against race conditions whereby
// a two or more concurrent attempts to select a node for a session occur
// (and we want to ensure that they route to the same server). note that
// rsession also has a defense against this whereby if a session is created
// on a node within 30 seconds of it being created on another node in the
// cluster it automatically terminates itself
class NodeSelectionCache : boost::noncopyable
{
private:
   NodeSelectionCache() {}
   friend NodeSelectionCache& cache();

public:
   std::vector<Node> lookup(const r_util::SessionContext& context)
   {
      std::vector<Node> nodes;

      LOCK_MUTEX(mutex_)
      {
         using namespace boost::posix_time;
         NodeSelectionMap::iterator it = ctxCache_.find(context);
         ptime now = second_clock::universal_time();
         if (it != ctxCache_.end())
         {
            ptime ts = it->second.timestamp;
            if ( (now - ts) < boost::posix_time::seconds(30) )
            {
               nodes = it->second.nodes;
               it->second.timestamp = now;
            }
            else
            {
               ctxCache_.erase(context);
            }
         }
         // If there's no specific cached value for this session, check the global cache for a recent node status
         // this is to limit the total number of node status requests sent in the cluster since they are expensive
         // and can be generated when errors occur proxying a request, i.e. to start a new rworkspaces on the least
         // busy node.
         if (nodes.empty())
         {
            if (!timeCache_.nodes.empty() && (now - timeCache_.timestamp) < boost::posix_time::seconds(2))
               nodes = timeCache_.nodes;
         }
      }
      END_LOCK_MUTEX

      return nodes;
   }

   void insert(const r_util::SessionContext& context, std::vector<Node> nodes)
   {
      NodeSelection selection;
      selection.timestamp = boost::posix_time::second_clock::universal_time();
      selection.nodes = nodes;

      LOCK_MUTEX(mutex_)
      {
         ctxCache_[context] = selection;

         timeCache_ = selection;
      }
      END_LOCK_MUTEX
   }

private:
   boost::mutex mutex_;
   struct NodeSelection
   {
      boost::posix_time::ptime timestamp;
      std::vector<Node> nodes;
   };
   typedef std::map<core::r_util::SessionContext, NodeSelection> NodeSelectionMap;
   NodeSelectionMap ctxCache_; // Stores session-id to NodeSelection map to ensure a session's requests follow the same route
   NodeSelection timeCache_;   // Stores the last NodeSelection collected, used to prevent too many node status collection requests
};

NodeSelectionCache& cache()
{
   static NodeSelectionCache instance;
   return instance;
}

void cachingSelectNodesHandler(SelectNodesHandler wrappedHandler,
                               const r_util::SessionContext& context,
                               std::vector<Node> nodes)
{
   if (nodes.size() > 0)
      cache().insert(context, nodes);

   wrappedHandler(nodes);
}

bool notAvailable(const NodeStatus& status)
{
   return !status.available();
}

bool compareBySessions(const NodeStatus& node1, const NodeStatus& node2)
{
   return node1.sessions.size() < node2.sessions.size();
}

bool compareByLoad(const NodeStatus& node1, const NodeStatus& node2)
{
   return (node1.load5 / std::max(node1.cores, 1)) < (node2.load5 / std::max(node2.cores, 1));
}

std::string selectedNode(std::vector<Node> nodes)
{
   if (nodes.size() > 0)
      return nodes[0].toString();
   else
      return std::string();
}

std::vector<Node> toNodes(std::vector<NodeStatus> nodeStatus,
                          const NodeStatus& priorityNode = NodeStatus())
{
   std::vector<Node> nodes;

   if (!priorityNode.empty())
      nodes.push_back(priorityNode.node);

   BOOST_FOREACH(const NodeStatus& status, nodeStatus)
   {
      if (status.node != priorityNode.node)
         nodes.push_back(status.node);
   }

   return nodes;
}

std::string nodeStatusDebug(const std::vector<NodeStatus>& nodeStatusList)
{
   std::string res;
   bool first = true;
   for (NodeStatus nodeStatus : nodeStatusList)
   {
      if (!first)
         res += ", ";
      else
         first = false;

      res += nodeStatus.node.host + ":" + nodeStatus.node.port + "(sessions=" + std::to_string(nodeStatus.sessions.size()) + ",load5=" + std::to_string(nodeStatus.load5) + ")";
   }
   return res;
}

std::vector<Node> balanceBySessions(std::vector<NodeStatus> nodeStatus)
{
   std::sort(nodeStatus.begin(), nodeStatus.end(), compareBySessions);
   std::vector<Node> nodes = toNodes(nodeStatus);

   DIAGNOSTICS("Selected node by sessions: " + selectedNode(nodes) + " from: " + nodeStatusDebug(nodeStatus));

   return nodes;
}

std::vector<Node> balanceByLoad(std::vector<NodeStatus> nodeStatus)
{
   std::sort(nodeStatus.begin(), nodeStatus.end(), compareByLoad);
   std::vector<Node> nodes = toNodes(nodeStatus);

   DIAGNOSTICS("Selected node by load: " + selectedNode(nodes) + " from: " + nodeStatusDebug(nodeStatus));

   return nodes;
}

std::vector<Node> balanceByHash(const std::string& username,
                                std::vector<NodeStatus> nodeStatus)
{
   // Avoid divide-by-zero for modulo operator in the unlikely case there are no nodes
   if (nodeStatus.size() == 0)
   {
      LOG_WARNING_MESSAGE("No available nodes to balance request");
      return toNodes(nodeStatus);
   }

   // compute a hash on the username
   uint64 hash = CityHash64(username.data(), username.length());

   // determine which bucket it falls in (and safe_convert to size_t)
   uint64 bucket = hash % nodeStatus.size();
   std::size_t selected = safe_convert::numberTo<std::size_t>(bucket, 0);

   DIAGNOSTICS("Selected node by hash: "
               + nodeStatus[selected].node.toString());

   // return the nodes with the selected one first
   return toNodes(nodeStatus, nodeStatus[selected]);
}

void handleCustomResult(const core::system::ProcessResult& result,
                        std::vector<NodeStatus> nodeStatus,
                        SelectNodesHandler handler)
{
   NodeStatus priorityNode;

   if (result.exitStatus != EXIT_SUCCESS)
   {
      LOG_ERROR_MESSAGE("Unexpected error running " +
                        config().balancerScript().getAbsolutePath() +
                        ": " + result.stdErr);
   }
   else
   {
      // find the returned node in our list
      std::string node = boost::algorithm::trim_copy(result.stdOut);
      BOOST_FOREACH(NodeStatus status, nodeStatus)
      {
         if (status.node.toString() == node)
         {
            priorityNode = status;
            break;
         }
      }

      if (priorityNode.empty())
      {
         LOG_WARNING_MESSAGE("Node returned by balancing script is not one "
                             "of the available nodes (" + node + ")");
      }
   }

   // if we have a priorityNode then select it, otherwise fall back to session
   if (!priorityNode.empty())
   {
      DIAGNOSTICS("Selected node by custom: " + priorityNode.node.toString());

      handler(toNodes(nodeStatus, priorityNode));  
   }
   else
      handler(balanceBySessions(nodeStatus));
}

void balanceByCustom(const std::string& username,
                     std::vector<NodeStatus> nodeStatus,
                     SelectNodesHandler handler)
{
   // build the list of nodes
   std::vector<std::string> nodes;
   BOOST_FOREACH(const NodeStatus status, nodeStatus)
   {
      nodes.push_back(status.node.toString());
   }
   std::string nodeList =  boost::algorithm::join(nodes, ",");

   // create the environment for the balancer script
   core::system::Options env;
   core::system::environment(&env);
   core::system::setenv(&env, "RSTUDIO_USERNAME", username);
   core::system::setenv(&env, "RSTUDIO_NODES", nodeList);
   core::system::ProcessOptions options;
   options.environment = env;

   // run the balancer script asynchronously
   FilePath scriptPath = config().balancerScript();
   Error error = server::process_supervisor::runProgram(
                    scriptPath.getAbsolutePath(),
                    std::vector<std::string>(),
                    std::string(),
                    options,
                    boost::bind(handleCustomResult, _1, nodeStatus, handler));
   if (error)
   {
      error.addProperty("script", scriptPath.getAbsolutePath());
      LOG_ERROR(error);
      handler(balanceBySessions(nodeStatus));
   }
}

} // anonymous namespace



void selectNodes(const r_util::SessionContext& context,
                 std::vector<NodeStatus> nodeStatus,
                 SelectNodesHandler handler)
{
   // see if there is a cached value
   std::vector<Node> cachedNodes = cache().lookup(context);
   if (!cachedNodes.empty())
   {
      DIAGNOSTICS("Selected node from cache: " + selectedNode(cachedNodes));
      handler(cachedNodes);
      return;
   }

   // remove unavailable nodes
   nodeStatus.erase(
      std::remove_if(nodeStatus.begin(), nodeStatus.end(), notAvailable),
      nodeStatus.end()
   );

   // convert to a handler that will cache it's results
   handler = boost::bind(cachingSelectNodesHandler, handler, context, _1);

   // if this is a custom balancer then fulfill it async
   if (config().balancer() == BalancerCustom)
   {
      balanceByCustom(context.username, nodeStatus, handler);
   }
   // otherwise call the appropriate sync balancer function
   else
   {
      switch(config().balancer())
      {
         case BalancerSessions:
            handler(balanceBySessions(nodeStatus));
            break;

         case BalancerLoad:
            handler(balanceByLoad(nodeStatus));
            break;

         case BalancerHashed:
            handler(balanceByHash(context.username + context.scope.project(),
                                  nodeStatus));
            break;

         default:
            LOG_ERROR_MESSAGE("Unexpected balancer in load balancing config");
            handler(balanceBySessions(nodeStatus));
            break;
      }
   }
}


} // namespace load_balancer
} // namespace server
} // namespace rstudio
