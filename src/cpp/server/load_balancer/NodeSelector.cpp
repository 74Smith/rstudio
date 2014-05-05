/*
 * NodeSelector.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>

#include <core/system/Process.hpp>
#include <core/system/Environment.hpp>

#include "CityHash.hpp"

#include "Config.hpp"

using namespace core;

namespace server {
namespace load_balancer {

namespace {

bool notAvailable(const NodeStatus& status)
{
   return !status.available();
}

bool compareBySessions(const NodeStatus& node1, const NodeStatus& node2)
{
   return node1.sessions < node2.sessions;
}

bool compareByLoad(const NodeStatus& node1, const NodeStatus& node2)
{
   return (node1.load15 / node1.cores) < (node2.load15 / node2.cores);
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

std::vector<Node> balanceBySessions(std::vector<NodeStatus> nodeStatus)
{
   std::sort(nodeStatus.begin(), nodeStatus.end(), compareBySessions);
   return toNodes(nodeStatus);
}

std::vector<Node> balanceByLoad(std::vector<NodeStatus> nodeStatus)
{
   std::sort(nodeStatus.begin(), nodeStatus.end(), compareByLoad);
   return toNodes(nodeStatus);
}

std::vector<Node> balanceByHash(const std::string& username,
                                std::vector<NodeStatus> nodeStatus)
{
   // compute a hash on the username
   uint64 hash = CityHash64(username.data(), username.length());

   // determine which bucket it falls in (and safe_convert to size_t)
   uint64 bucket = hash % nodeStatus.size();
   std::size_t selected = safe_convert::numberTo<std::size_t>(bucket, 0);

   // return the nodes with the selected one first
   return toNodes(nodeStatus, nodeStatus[selected]);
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

   // priority node
   NodeStatus priorityNode;

   // run the balancer script to determine the priority node
   FilePath scriptPath = config().balancerScript();
   core::system::ProcessResult result;
   Error error = core::system::runProgram(scriptPath.absolutePath(),
                                          std::vector<std::string>(),
                                          std::string(),
                                          options,
                                          &result);
   if (error)
   {
      LOG_ERROR(error);
   }
   else if (result.exitStatus != EXIT_SUCCESS)
   {
      LOG_ERROR_MESSAGE("Unexpected error running " + scriptPath.absolutePath()
                        + ": " + result.stdErr);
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

   // call the handler
   handler(toNodes(nodeStatus, priorityNode));
}



} // anonymous namespace

void selectNodes(const std::string& username,
                 std::vector<NodeStatus> nodeStatus,
                 SelectNodesHandler handler)
{
   // remove unavailable nodes
   nodeStatus.erase(
      std::remove_if(nodeStatus.begin(), nodeStatus.end(), notAvailable),
      nodeStatus.end()
   );

   // select balancer
   switch(config().balancer())
   {
      case BalancerSessions:
         handler(balanceBySessions(nodeStatus));
         break;

      case BalancerLoad:
         handler(balanceByLoad(nodeStatus));
         break;

      case BalancerHashed:
         handler(balanceByHash(username, nodeStatus));
         break;

      case BalancerCustom:
         balanceByCustom(username, nodeStatus, handler);
         break;

      default:
         LOG_ERROR_MESSAGE("Unexpected balancer in load balancing config");
         handler(balanceBySessions(nodeStatus));
         break;
   }
}


} // namespace load_balancer
} // namespace server
