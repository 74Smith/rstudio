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

#include <boost/utility.hpp>

namespace core {
   class Error;
}

namespace server {
namespace load_balancer {

struct Node
{
   std::string address;
   std::string port;
};

class Config : boost::noncopyable
{
private:
   // singleton
   Config() {}
   friend Config& config();

public:
   core::Error read();

   bool isActive() const
   {
      return !localNode().empty();
   }

   std::string localNode() const
   {
      return std::string(localNode_.c_str());
   }

   std::vector<std::string> nodes(
                  const std::string& priorityNode = std::string()) const;

   std::set<std::string> ipAddresses()
   {
      return ipAddresses_;
   }

private:
   std::string localNode_;
   std::vector<std::string> nodes_;
   std::set<std::string> ipAddresses_;
};

Config& config();

} // namespace load_balancer
} // namespace server

#endif // SERVER_LOAD_BALANCER_CONFIG_HPP

