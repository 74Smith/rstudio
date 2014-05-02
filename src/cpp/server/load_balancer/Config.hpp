/*
 * Config.hpp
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

#ifndef SERVER_LOAD_BALANCER_CONFIG_HPP
#define SERVER_LOAD_BALANCER_CONFIG_HPP

#include <string>
#include <vector>
#include <set>
#include <iosfwd>

#include <boost/utility.hpp>

#include <core/Thread.hpp>
#include <core/FilePath.hpp>

namespace core {
   class Error;
}

namespace server {
namespace load_balancer {

struct Node
{
   Node() {}

   Node(const std::string& address, const std::string& port)
      : address(address), port(port)
   {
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
};

enum Balancer
{
   BalancerSessions,
   BalancerLoad,
   BalancerHashed,
   BalancerCustom
};

class Config : boost::noncopyable
{
private:
   // singleton
   Config() : balancer_(BalancerSessions) {}
   friend Config& config();

public:
   core::Error read();

   bool isActive() const
   {
      return !localNode().empty();
   }

   Node localNode() const;

   std::vector<Node> nodes(const Node& priorityNode = Node()) const;

   std::set<std::string> ipAddresses() const;

   Balancer balancer() const;

   core::FilePath balancerScript() const;

private:
   mutable boost::mutex mutex_;
   Node localNode_;
   std::vector<Node> nodes_;
   std::set<std::string> ipAddresses_;
   Balancer balancer_;
   core::FilePath balancerScript_;
};

std::ostream& operator<<(std::ostream& os, const Config& config);

Config& config();

} // namespace load_balancer
} // namespace server

#endif // SERVER_LOAD_BALANCER_CONFIG_HPP

