/*
 * Node.hpp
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

#ifndef SERVER_LOAD_BALANCER_NODE_HPP
#define SERVER_LOAD_BALANCER_NODE_HPP

#include <iostream>
#include <iomanip>
#include <string>

#include <boost/foreach.hpp>

#include <core/StringUtils.hpp>
#include <core/http/URL.hpp>
#include <core/system/PosixSystem.hpp>
#include <shared_core/DateTime.hpp>

#include <server_core/SecureDictionary.hpp>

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
   Deleting,
   FailedToResolve,
   CookieInvalidHash,
   CookieInvalidPermissions,
   LauncherKeyInvalidPermissions,
   LauncherKeyInvalid,
   LauncherKeyReadError,
   InvalidLicense,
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
   std::string secureCookieKey;
   std::string launcherPem;
   std::string launcherPub;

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
      if (boost::iequals(value, "https"))
         protocol = ClusterProtocol::Https;
      else if (boost::iequals(value, "https no verify"))
         protocol = ClusterProtocol::HttpsNoVerify;
      else if (boost::iequals(value, "http"))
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

   Node(const std::string& host, const std::string& ip, const std::string& port)
      : host(host), ip(ip), port(port)
   {
   }

   Node(const std::string& id, const std::string& host, const std::string& ip,
        const std::string& port, const std::string& lastSeen, const std::string& statusString)
      : id(id), host(host), ip(ip), port(port), lastSeen(lastSeen)
   {
      setDbStatus(statusString);
   }

   Node(const std::string& node)
   {
      if (!node.empty() && node[0] == '[')
      {
         size_t bracket = node.find(']');
         if (bracket != std::string::npos)
         {
            host = node.substr(1, bracket - 1);
            if (bracket + 1 < node.size() && node[bracket + 1] == ':')
               port = node.substr(bracket + 2);
         }
         else
         {
            host = node;
         }
      }
      else
      {
         size_t idx = node.find(':');
         if (idx != std::string::npos)
         {
            host = node.substr(0, idx);
            port = node.substr(idx + 1);
         }
         else
         {
            host = node;
         }
      }
   }

   // The node's ID, Primary Key in DB
   std::string id;

   // The node's Cluster ID
   std::string clusterId;

   // The node's host, either a hostname (e.g. server1.corpname.com) or a raw IP
   std::string host;

   // The node's resolved IP address
   std::string ip;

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
         return core::http::URL::formatHostPort(host, port);
   }

   std::string toDebugString() const
   {
      return toString() + " (" + getDbStatus() + ") - " + std::to_string(getLastSeenMinutes()) + "m ago";
   }

   bool operator==(const Node& other) const
   {
      if (ip.empty() || other.ip.empty())
      {
         // if we haven't resolved both nodes, compare based on the address/host
         return host == other.host &&
                port == other.port;
      }

      // if both nodes are resolved, compare IP addresses directly
      return ip == other.ip &&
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
         case DbNodeStatus::Online:
            return "Online";
         case DbNodeStatus::Deleting:
            return "Deleting";
         case DbNodeStatus::LauncherKeyInvalid:
            return "Invalid launcher key";
         case DbNodeStatus::LauncherKeyReadError:
            return "Error reading launcher key";
         case DbNodeStatus::InvalidLicense:
            return "Invalid license";
   
         default:
            return "Offline";
      }
   }

   void setDbStatus(const std::string& status)
   {
      if (boost::iequals(status, "online"))
         dbStatus = DbNodeStatus::Online;
      else if (boost::iequals(status, "failed to resolve"))
         dbStatus = DbNodeStatus::FailedToResolve;
      else if (boost::iequals(status, "invalid secure cookie key"))
         dbStatus = DbNodeStatus::CookieInvalidHash;
      else if (boost::iequals(status, "invalid permissions on secure cookie key"))
         dbStatus = DbNodeStatus::CookieInvalidPermissions;
      else if (boost::iequals(status, "starting"))
         dbStatus = DbNodeStatus::Starting;
      else if (boost::iequals(status, "deleting"))
         dbStatus = DbNodeStatus::Deleting;
      else if (boost::iequals(status, "invalid launcher key"))
         dbStatus = DbNodeStatus::LauncherKeyInvalid;
      else if (boost::iequals(status, "error reading launcher key"))
         dbStatus = DbNodeStatus::LauncherKeyReadError;
      else if (boost::iequals(status, "invalid license"))
         dbStatus = DbNodeStatus::InvalidLicense;
      else
         dbStatus = DbNodeStatus::Offline;
   }

   boost::posix_time::ptime getLastSeenTime() const
   {
      using namespace boost::posix_time;
      ptime utcTime;
      if (date_time::parseUtcTimeFromFormatString(lastSeen, date_time::kIso8601Format, &utcTime))
         return utcTime;
      return not_a_date_time;
   }

   int getLastSeenMinutes() const
   {
      using namespace boost::posix_time;
      ptime lastSeen = getLastSeenTime();
      if (lastSeen == not_a_date_time)
         return -1;

      return time_duration (second_clock::universal_time() - lastSeen).total_seconds() / 60;
   }

};

struct NodeSessionInfo
{
   NodeSessionInfo() : pid(0) {}
   PidType pid;
   std::string username;
   std::string type;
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
   std::vector<NodeSessionInfo> sessions;

   bool empty() const { return node.empty(); }

   bool available() const { return reachable && online; }
};

inline std::ostream& operator<<(std::ostream& os, const NodeStatus& status)
{
   os << status.node.toString();
   if (!status.node.ip.empty() && status.node.host != status.node.ip)
      os << " - " << status.node.ip;
   if (!status.reachable)
      os << " (unreachable)";
   else if (!status.online)
      os << " (offline)";

   os << std::setprecision(2)
      << "  Load: " << status.load1 << ", " << status.load5 << ", "
      << status.load15 << std::endl;

   BOOST_FOREACH(const NodeSessionInfo& session, status.sessions)
   {
      os << "   " << session.pid << " - " << session.username << " " << session.type << std::endl;
   }

   return os;
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio

#endif // SERVER_LOAD_BALANCER_NODE_HPP
