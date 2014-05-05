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

#include <boost/foreach.hpp>

#include <core/Error.hpp>

#include "Config.hpp"

using namespace core;

namespace server {
namespace load_balancer {

namespace {

bool notAvailable(const NodeStatus& status)
{
   return !status.available();
}

std::vector<Node> pickFirstNode(std::vector<NodeStatus> nodeStatus)
{
   std::vector<Node> nodes;
   if (nodeStatus.size() > 0)
      nodes.push_back(nodeStatus[0].node);
   return nodes;
}

std::vector<Node> balanceBySessions(std::vector<NodeStatus> nodeStatus)
{
   return pickFirstNode(nodeStatus);
}

std::vector<Node> balanceByLoad(std::vector<NodeStatus> nodeStatus)
{
   return pickFirstNode(nodeStatus);
}

std::vector<Node> balanceByHash(std::vector<NodeStatus> nodeStatus)
{
   return pickFirstNode(nodeStatus);
}

void balanceByCustom(const std::string& username,
                     std::vector<NodeStatus> nodeStatus,
                     SelectNodesHandler handler)
{
   handler(pickFirstNode(nodeStatus));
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
         handler(balanceByHash(nodeStatus));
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
