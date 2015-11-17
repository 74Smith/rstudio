/*
 * Node.hpp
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

#ifndef SERVER_LOAD_BALANCER_NODE_HPP
#define SERVER_LOAD_BALANCER_NODE_HPP

#include <iostream>
#include <iomanip>
#include <string>

#include <boost/foreach.hpp>

#include <core/system/PosixSystem.hpp>

#define kLoadBalancerPath "/load-balancer"

namespace rstudio {
namespace server {
namespace load_balancer {

struct Node
{
   Node() {}

   Node(const std::string& address, const std::string& port)
      : address(address), port(port)
   {
   }

   Node(const std::string& node)
   {
      size_t idx = node.find(':');
      if (idx != std::string::npos)
      {
         address = node.substr(0, idx);
         port = node.substr(idx+1);
      }
      else
      {
         address = node;
      }
   }

   std::string address;
   std::string port;

   bool empty() const { return address.empty(); }

   std::string toString() const
   {
      if (empty())
         return std::string();
      else
         return address + ":" + port;
   }

   bool operator==(const Node& other) const
   {
      return address == other.address &&
             port == other.port;
   }

   bool operator!=(const Node& other) const
   {
      return !(*this == other);
   }

   bool operator<(const Node &other) const {
       return address < other.address ||
              (address == other.address && port < other.port);
   }
};

struct NodeStatus
{
   static NodeStatus unreachable(const Node& node)
   {
      NodeStatus status;
      status.node = node;
      status.reachable = false;
      status.online = false;
      return status;
   }

   static NodeStatus offline(const Node& node)
   {
      NodeStatus status;
      status.node = node;
      status.reachable = true;
      status.online = false;
      return status;
   }

   NodeStatus()
      : reachable(false),
        online(false),
        cores(0),
        load1(0),
        load5(0),
        load15(0)
   {
   }
   Node node;
   bool reachable;
   bool online;
   int cores;
   double load1;
   double load5;
   double load15;
   std::vector<core::system::ProcessInfo> sessions;

   bool empty() const { return node.empty(); }

   bool available() const { return reachable && online; }
};

inline std::ostream& operator<<(std::ostream& os, const NodeStatus& status)
{
   os << status.node.toString();
   if (!status.reachable)
      os << " (unreachable)";
   else if (!status.online)
      os << " (offline)";

   os << std::setprecision(2)
      << "  Load: " << status.load1 << ", " << status.load5 << ", "
      << status.load15 << std::endl;

   BOOST_FOREACH(const core::system::ProcessInfo& session, status.sessions)
   {
      os << "   " << session << std::endl;
   }

   return os;
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio

#endif // SERVER_LOAD_BALANCER_NODE_HPP

