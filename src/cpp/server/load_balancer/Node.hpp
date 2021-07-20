/*
 * Node.hpp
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

#ifndef SERVER_LOAD_BALANCER_NODE_HPP
#define SERVER_LOAD_BALANCER_NODE_HPP

#include <iostream>
#include <iomanip>
#include <string>

#include <boost/foreach.hpp>

#include <core/StringUtils.hpp>
#include <core/system/PosixSystem.hpp>

#define kLoadBalancerPath "/load-balancer"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace load_balancer {

enum ClusterProtocol
{
   Undefined,
   Http,
   Https,
   HttpsNoVerify
};

// The DbNodeStatus represents what this node believes its own status to be. This differs from the
// NodeStatus class, which represents the current status of external nodes from the POV of the local
// node based on HTTP messages.
enum DbNodeStatus
{
   Offline,
   Starting,
   FailedToResolve,
   CookieInvalidHash,
   CookieInvalidPermissions,
   CookieMissing,
   Online
};

struct Cluster
{
   Cluster()
      : protocol(ClusterProtocol::Undefined)
   {
   }

   Cluster(std::string id, std::string keyHash, ClusterProtocol protocol)
      : id(id), keyHash(keyHash), protocol(protocol)
   {
   }

   std::string id;
   std::string keyHash;
   ClusterProtocol protocol;

   bool empty() const { return id.empty(); }

   std::string getProtocolAsString() const
   {
      switch (protocol)
      {
         case ClusterProtocol::Https:
            return "Https";
         case ClusterProtocol::HttpsNoVerify:
            return "Https no verify";
         case ClusterProtocol::Http:
            return "Http";
         default:
            return "";
     }
   }

   void setProtocol(const std::string& value)
   {
      if (string_utils::toUpper(value).compare("HTTPS") == 0)
         protocol = ClusterProtocol::Https;
      else if (string_utils::toUpper(value).compare("HTTPS NO VERIFY") == 0)
         protocol = ClusterProtocol::HttpsNoVerify;
      else if (string_utils::toUpper(value).compare("HTTP") == 0)
         protocol =  ClusterProtocol::Http;
      else
         protocol = ClusterProtocol::Undefined;
   }
};

struct Node
{
   Node() {}

   Node(const std::string& host, const std::string& port)
      : host(host), port(port)
   {
   }

   Node(const std::string& host, const std::string& ipv4, const std::string& port)
      : host(host), ipv4(ipv4), port(port)
   {
   }

   Node(const std::string& id, const std::string& host, const std::string& ipv4,
        const std::string& port, const std::string& lastSeen, const std::string& statusString)
      : id(id), host(host), ipv4(ipv4), port(port), lastSeen(lastSeen)
   {
      setDbStatus(statusString);
   }

   Node(const std::string& node)
   {
      size_t idx = node.find(':');
      if (idx != std::string::npos)
      {
         host = node.substr(0, idx);
         port = node.substr(idx+1);
      }
      else
      {
         host = node;
      }
   }

   // The node's ID, Primary Key in DB
   std::string id;

   // The node's Cluster ID
   std::string clusterId;

   // The node's host, either a hostname (e.g. server1.corpname.com) or a raw IP
   std::string host;

   // The node's IP address (currently ipv4 only)
   std::string ipv4;

   // The node's TCP port (e.g., 8787)
   std::string port;

   // DateTime value that the node last updated its entry
   std::string lastSeen;

   // Status field in database
   DbNodeStatus dbStatus;
   
   bool empty() const { return host.empty(); }

   std::string toString() const
   {
      if (empty())
         return std::string();
      else
         return host + ":" + port;
   }

   bool operator==(const Node& other) const
   {
      if (ipv4.empty() || other.ipv4.empty())
      {
         // if we haven't resolved both nodes, compare based on the address/host
         return host == other.host &&
                port == other.port;
      }

      // if both nodes are resolved, compare IP addresses directly
      return ipv4 == other.ipv4 &&
             port == other.port;
   }

   bool operator!=(const Node& other) const
   {
      return !(*this == other);
   }

   bool operator<(const Node &other) const
   {
       return host < other.host ||
              (host == other.host && port < other.port);
   }

   std::string getDbStatus() const
   {
      switch (dbStatus)
      {
         case DbNodeStatus::Starting:
            return "Starting";
         case DbNodeStatus::FailedToResolve:
            return "Failed to resolve";
         case DbNodeStatus::CookieInvalidHash:
            return "Invalid secure cookie key";
         case DbNodeStatus::CookieInvalidPermissions:
            return "Invalid permissions on secure cookie key";
         case DbNodeStatus::CookieMissing:
            return "Missing secure cookie key";
         case DbNodeStatus::Online:
            return "Online";
   
         default:
            return "Offline";
      }
   }

   void setDbStatus(const std::string& status)
   {
      if (core::string_utils::toUpper(status).compare("ONLINE") == 0)
         dbStatus = DbNodeStatus::Online;
      else if (core::string_utils::toUpper(status).compare("FAILED TO RESOLVE") == 0)
         dbStatus = DbNodeStatus::FailedToResolve;
      else if (core::string_utils::toUpper(status).compare("INVALID SECURE COOKIE KEY") == 0)
         dbStatus = DbNodeStatus::CookieInvalidHash;
      else if (core::string_utils::toUpper(status).compare("INVALID PERMISSIONS ON SECURE COOKIE KEY") == 0)
         dbStatus = DbNodeStatus::CookieInvalidPermissions;
      else if (core::string_utils::toUpper(status).compare("MISSING SECURE COOKIE KEY") == 0)
         dbStatus = DbNodeStatus::CookieMissing;
      else if (core::string_utils::toUpper(status).compare("STARTING") == 0)
         dbStatus = DbNodeStatus::Starting;
      else
         dbStatus = DbNodeStatus::Offline;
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
   if (!status.node.ipv4.empty() && status.node.host != status.node.ipv4)
      os << " - " << status.node.ipv4;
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
