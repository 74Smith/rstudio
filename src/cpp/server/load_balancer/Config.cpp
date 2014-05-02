/*
 * Config.cpp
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

#include "Config.hpp"

#include <set>

#include <boost/foreach.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <core/Log.hpp>
#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/SafeConvert.hpp>

#include <core/system/PosixSystem.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace core;

namespace server {
namespace load_balancer {


Error Config::read()
{
   LOCK_MUTEX(mutex_)
   {
      // clear existing data
      localNode_ = Node();
      nodes_.clear();
      ipAddresses_.clear();

      // check for load balancer config file
      FilePath configFile("/etc/rstudio/load-balancer");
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
         BOOST_FOREACH(std::string line, lines)
         {
            if (line == "[nodes]")
            {
               section = "nodes";
               continue;
            }

            if (section == "nodes")
            {
               // TODO: use a regex here!

               // determine the node
               Node node;
               std::size_t colonPos = line.find(':');
               if (colonPos != std::string::npos)
               {
                  node.address = line.substr(0, colonPos);
                  node.port = line.substr(colonPos + 1);
               }
               else
               {
                  node.address = line;
                  node.port = wwwPort;
               }

               // add the node
               nodes_.push_back(node);

               // add address to whitelist
               ipAddresses_.insert(node.address);
            }
         }

         // determine the local ip
         std::vector<core::system::IpAddress> addresses;
         error = core::system::ipAddresses(&addresses);
         if (error)
            return error;
         BOOST_FOREACH(const core::system::IpAddress address, addresses)
         {
            Node localNode(address.addr, wwwPort);
            if (std::find(nodes_.begin(), nodes_.end(), localNode)
                                                         != nodes_.end())
            {
               localNode_ = localNode;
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
              "/etc/rstudio/load-balancer include one of this machine's "
              "addresses (use the ifconfig utility to enumerate the addresses)",
              ERROR_LOCATION);
         }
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

std::set<std::string> Config::ipAddresses()
{
   std::set<std::string> ipAddresses;
   LOCK_MUTEX(mutex_)
   {
      ipAddresses = ipAddresses_;
   }
   END_LOCK_MUTEX

   return ipAddresses;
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

Config& config()
{
   static Config instance;
   return instance;
}

} // namespace load_balancer
} // namespace server
