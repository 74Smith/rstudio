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
#include <iostream>

#include <boost/regex.hpp>
#include <boost/foreach.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <core/Log.hpp>
#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/SafeConvert.hpp>

#include <core/system/FileMode.hpp>
#include <core/system/PosixSystem.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace core;

namespace server {
namespace load_balancer {

namespace {

Error invalidLineError(const std::string& line, const ErrorLocation& location)
{
   return systemError(
      boost::system::errc::protocol_error,
      "Invalid line in /etc/rstudio/load-balancer config file: " +
      line + "; Lines must either be section headers or a "
      "value within a section.",
      location);
}

Error requiredFieldError(const std::string& name, const ErrorLocation& location)
{
   return systemError(
      boost::system::errc::protocol_error,
      "The config field '" + name + "' is required however was not specified "
      "within /etc/rstudio/load-balancer",
      location);
}

} // anonymous namespace


Error Config::read()
{
   LOCK_MUTEX(mutex_)
   {
      // clear existing data
      localNode_ = Node();
      nodes_.clear();
      ipAddresses_.clear();
      balancer_ = BalancerSessions;
      balancerScript_ = FilePath();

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
         std::string balancer;
         BOOST_FOREACH(const std::string& line, lines)
         {
            // check for a section
            boost::regex re("\\[\\s*([\\d\\w\\-]+)\\s*\\]");
            boost::smatch matches ;
            if (boost::regex_match(line, matches, re))
            {
               std::string name = string_utils::toLower(matches[1]);
               if (name == "config" || name == "nodes")
               {
                  section = name;
               }
               else
               {
                  return systemError(
                      boost::system::errc::protocol_error,
                      "Unknown section name in "
                      "/etc/rstudio/load-balancer: '" + name + "'.",
                      ERROR_LOCATION);
               }
            }
            else if (section == "config")
            {
               boost::regex re("\\s*([\\w\\d\\-]+)\\s*=\\s*([\\w\\d\\-]+)");
               boost::smatch matches;
               if (boost::regex_match(line, matches, re))
               {
                  std::string name = matches[1];
                  if (name == "balancer")
                  {
                     balancer = matches[2];
                  }
                  else
                  {
                     return systemError(
                         boost::system::errc::protocol_error,
                         "Unrecognized field in [config] section: " + name,
                         ERROR_LOCATION);
                  }
               }
               else
               {
                  return invalidLineError(line, ERROR_LOCATION);
               }
            }
            else if (section == "nodes")
            {
               boost::regex re("(\\d+\\.\\d+\\.\\d+\\.\\d+)(:\\d+)?");
               boost::smatch matches ;
               if (boost::regex_match(line, matches, re))
               {
                  Node node;
                  node.address = matches[1];
                  if (matches.length() == 3)
                     node.port = std::string(matches[2]).substr(1);
                  else
                     node.port = wwwPort;
                  nodes_.push_back(node);
                  ipAddresses_.insert(node.address);
               }
               else
               {
                  return systemError(
                      boost::system::errc::protocol_error,
                     "Invalid node specifier found in "
                     "/etc/rstudio/load-balancer: '" + line + "'.",
                      ERROR_LOCATION);
               }
            }
            else
            {
               return invalidLineError(line, ERROR_LOCATION);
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

         // do additional validation
         if (!balancer.empty())
         {
            if (balancer == "sessions")
               balancer_ = BalancerSessions;
            else if (balancer == "system-load")
               balancer_ = BalancerLoad;
            else if (balancer == "hashed")
               balancer_ = BalancerHashed;
            else if (balancer.find('/') != std::string::npos)
            {
               if (FilePath::exists(balancer))
               {
                  balancerScript_ = FilePath(balancer);
                  balancer_ = BalancerCustom;
               }
               else
               {
                  return systemError(
                    boost::system::errc::no_such_file_or_directory,
                    "The specified balancer script (" + balancer + ") does "
                    "not exist.",
                    ERROR_LOCATION);
               }
            }
            else
            {
               return systemError(
                 boost::system::errc::invalid_argument,
                 "Invalid value (" + balancer + ") for balancer in "
                 "/etc/rstudio/load-balancer "
                 "(valid values are 'sessions', 'system-load', 'hashed', or "
                 "the full path to a script to delegate balancing to)",
                 ERROR_LOCATION);
            }
         }
         else
         {
            return requiredFieldError("balancer", ERROR_LOCATION);
         }

         // validate that there is a secure-cookie-key and that it
         // has the correct permissions
         // sudo sh -c "echo `uuid` > /etc/rstudio/secure-cookie-key"
         // sudo chmod 0600 /etc/rstudio/secure-cookie-key
         FilePath cookieKey("/etc/rstudio/secure-cookie-key");
         if (cookieKey.exists())
         {
            using namespace core::system;
            FileMode fileMode;
            Error error = getFileMode(cookieKey, &fileMode);
            if (error)
               return error;

            if (fileMode != UserReadWriteMode)
            {
               return systemError(
                  boost::system::errc::permission_denied,
                  "The config file " + cookieKey.absolutePath() + " must have "
                  "user read/write permissions (to protect it's contents). "
                  "Please change it's permissions to user read/write as "
                  "follows: chmod 0600 " + cookieKey.absolutePath(),
                  ERROR_LOCATION);
            }
         }
         else
         {
            return systemError(
               boost::system::errc::no_such_file_or_directory,
               "The config file " + cookieKey.absolutePath() + " must be "
               "provided for all servers defined as load-balancer nodes. "
               "Create this file and change it's file permissions to user "
               "read/write as follows: chmod 0600 " + cookieKey.absolutePath(),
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

std::set<std::string> Config::ipAddresses() const
{
   std::set<std::string> ipAddresses;
   LOCK_MUTEX(mutex_)
   {
      ipAddresses = ipAddresses_;
   }
   END_LOCK_MUTEX

   return ipAddresses;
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


std::ostream& operator<<(std::ostream& os, const Config& config)
{
   os << "local-node = " << config.localNode().toString() << std::endl;
   os << "balancer = " << config.balancer() << std::endl;
   os << "balancer-script = " << config.balancerScript() << std::endl;
   os << std::endl;

   os << "[nodes]" << std::endl;
   BOOST_FOREACH(const Node& node, config.nodes())
   {
      os << node.toString() << std::endl;
   }
   os << std::endl;

   os << "[ip-addresses]" << std::endl;
   BOOST_FOREACH(const std::string& ip, config.ipAddresses())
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
