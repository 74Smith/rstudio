/*
 * NodeResolver.cpp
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

#include "NodeResolver.hpp"

#include <boost/asio.hpp>
#include <boost/regex.hpp>

#include <core/DateTime.hpp>
#include <core/Log.hpp>
#include <core/Random.hpp>

#include <openssl/x509.h>

#include <shared_core/Error.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include <server/positron/Positron.hpp>

#include <server_core/http/SecureCookie.hpp>

#include "CityHash.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace load_balancer {


int getNextId(const std::vector<Node>& nodes)
{
   int nodeId = 1;
   if (!nodes.empty())
   {
      try
      {
         auto max =
             std::max_element(nodes.begin(),
                              nodes.end(),
                              [](const Node& a, const Node& b)
                              { return std::stoi(a.id) < std::stoi(b.id); });
         nodeId = std::stoi(max->id) + 1;
      }
      catch (const std::exception& e)
      {
         LOG_ERROR_MESSAGE("Could not determine next Node ID.");
      }
   }
   return nodeId;
}

Cluster resolveCluster(const std::string& launcherPub, const std::string& launcherPem,
   bool sslEnabled, bool verifySslCerts)
{
   Cluster cluster;
   cluster.id = "1";
   cluster.secureCookieKey = http::secure_cookie::getKey();
   uint64 hash = CityHash64(cluster.secureCookieKey.data(),
                            cluster.secureCookieKey.length());
   cluster.keyHash = std::to_string(hash);
   cluster.protocol = sslEnabled
                          ? (verifySslCerts ? ClusterProtocol::HttpsNoVerify
                                            : ClusterProtocol::Https)
                          : ClusterProtocol::Http;
   cluster.launcherPub = launcherPub;
   cluster.launcherPem = launcherPem;

   if (server::positron::options().enabled() && server::positron::validInstallation())
      cluster.positronVersion = server::positron::positronVersion().toStr();

   return cluster;
}

void getDefaultPort(const Cluster& cluster, std::string* pPort)
{
   *pPort =
       server::options().wwwPort(cluster.protocol != ClusterProtocol::Http);
}

Error getDefaultHost(const Cluster& cluster,
                     std::string* pHost,
                     std::string* pIp)
{
   // When a host is not explicitly defined, we need to do some guess work
   // to determine the address other nodes can reach us at

   // First check if wwwAddress and wwwRootPath have been set
   *pHost = server::options().wwwAddress();
   if (*pHost != "0.0.0.0" && *pHost != "::")
   {
      if (server::options().wwwRootPath() != kRequestDefaultRootPath)
         pHost->append(server::options().wwwRootPath());
      if (pIp != nullptr)
      {
         Node node;
         node.host = *pHost;
         getDefaultPort(cluster, &node.port);
         resolveIp(&node, "Failed to resolve address for load balanced node using default for missing www-host-name when configured with www-address: " + *pHost);
         *pIp = node.ip;
      }
      std::string port;
      getDefaultPort(cluster, &port);
      LOG_INFO_MESSAGE("Load balancer default for missing www-host-name using rserver.conf www-address and www-root-path at " + *pHost + ":" + port);
      return Success();
   }

   // Attempt to retrieve hostname from syscall
   char buffer[256];
   int status = ::gethostname(buffer, 255);
   if (status == 0)
   {
      // If successful, attempt to resolve this to an IP
      std::string hostname = std::string(buffer);
      Node node;
      node.host = hostname;
      getDefaultPort(cluster, &node.port);
      Error error = resolveIp(&node, "Unable to resolve ip-address for system hostname: " + hostname + " - in default check for missing www-host-name. Using system ip-address. ");
      if (!error)
      {
         *pHost = hostname;
         if (pIp != nullptr)
            *pIp = node.ip;
         LOG_INFO_MESSAGE("Load balancer default for missing www-host-name using system hostname: " + *pHost + ":" + node.port);
         return Success();
      }
   }

   // TODO: If using SSL, attempt to resolve the hostname from the installed certificate
   
   // Iterate over raw IP addresses and choose first non-local

   std::vector<core::system::posix::IpAddress> addresses;
   Error error = core::system::ipAddresses(&addresses);
   if (error)
   {
      error.addProperty("description",
                        "Could not resolve host from IP address");
      return error;
   }

   std::string ipType = getServerStringOption(kLoadBalancerIpType);
   for (const core::system::posix::IpAddress& ip : addresses)
   {
      // TODO: Do we need to pass and check 'ec' here?
      boost::asio::ip::address address = boost::asio::ip::make_address(ip.Address);
      
      // skip addresses that don't match the configured IP family
      if (ipType == kIpTypeV6 && !address.is_v6())
         continue;
      if (ipType == kIpTypeV4 && !address.is_v4())
         continue;

      if (!address.is_loopback() && !address.is_multicast())
      {
         *pHost = ip.Address;
         if (pIp != nullptr)
         {
            *pIp = ip.Address;
         }
         std::string port;
         getDefaultPort(cluster, &port);
         LOG_INFO_MESSAGE("Load balancer selected system ip-address: " + *pHost + ":" + port + " for intra-node communication. Set www-host-name or www-port to override.");
      }
   }
   return Success();
}

Error resolveIp(Node* pNode, const std::string& logDesc)
{
   using namespace boost::asio::ip;
   boost::asio::io_context ioContext;
   tcp::resolver resolver(ioContext);

   boost::system::error_code ec;
   std::string ipType = getServerStringOption(kLoadBalancerIpType);

   tcp::resolver::results_type results;
   if (ipType == kIpTypeV6)
      results = resolver.resolve(tcp::v6(), pNode->host, pNode->port, ec);
   else if (ipType == kIpTypeAny)
      results = resolver.resolve(pNode->host, pNode->port, ec);
   else
      results = resolver.resolve(tcp::v4(), pNode->host, pNode->port, ec);
   if (ec)
   {
      pNode->dbStatus = StatusCode::FailedToResolve;

      Error error = Error(ec, ERROR_LOCATION);
      error.addProperty("description", logDesc);
      error.addProperty("host", pNode->host);
      error.addProperty("port", pNode->port);
      LOG_ERROR(error);
      return error;
   }
   else
   {
      std::vector<Error> errorList;
      bool first = true;

      for (auto&& it : results)
      {
         std::string endpointAddress;
         try
         {
            endpointAddress = it.endpoint().address().to_string();
         }
         catch (boost::system::system_error& err)
         {
            Error error = Error(err.code(), ERROR_LOCATION);
            error.addProperty("host", pNode->host);
            error.addProperty("port", pNode->port);
            if (first)
            {
               first = false;
               error.addProperty("description", logDesc);
            }
            errorList.push_back(error);
            continue;
         }

         if (!it.endpoint().address().is_loopback() &&
             !it.endpoint().address().is_multicast())
         {
            LOG_DEBUG_MESSAGE("Resolved load-balanced host '" + pNode->host +
                              "' to '" + endpointAddress + "'");
  
            // Save the resolved IP
            pNode->ip = endpointAddress;
            if (getServerBoolOption(kResolveLoadBalancerNodes))
            {
               // If enabled by preference, use the resolved form of the
               // address instead of the hostname. Earlier versions always
               // did this, but it's not compatible with SSL unless the
               // resolved address (IP) is in the SSL cert's CN/SAN (not
               // common).
               pNode->host = endpointAddress;
            }
            return Success();
         }
      }

      for (auto&& it : errorList)
      {
         LOG_ERROR(it);
      }

      pNode->dbStatus = StatusCode::FailedToResolve;
      Error error = systemError(boost::system::errc::bad_address,
                                "Unable to resolve ip-address for hostname: '" + pNode->host + "'",
                                ERROR_LOCATION);
      error.addProperty("description", logDesc);
      LOG_ERROR(error);
      return error;
   }
}

// Add option to resolveNode with known host so we don't reset what we've stored
// in the DB
Node resolveNode(int id, const Cluster& cluster, const std::string& nodeText)
{
   Node node;
   node.dbStatus = StatusCode::Starting;

   if (nodeText.empty())
   {
      // resolve host before setting any variables so if we fail, an empty node
      // is returned
      Error error = getDefaultHost(cluster, &node.host, &node.ip);
      if (error)
      {
         node.dbStatus = StatusCode::FailedToResolve;
         error.addProperty("description",
                           "Could not resolve node - unknown host.");
         LOG_ERROR(error);
         return node;
      }
   }
   else
   {
      // IPv6 bracketed address: [addr] or [addr]:port
      if (nodeText[0] == '[')
      {
         size_t bracket = nodeText.find(']');
         if (bracket != std::string::npos)
         {
            node.host = nodeText.substr(1, bracket - 1);
            if (bracket + 1 < nodeText.size() && nodeText[bracket + 1] == ':')
               node.port = nodeText.substr(bracket + 2);
         }
         else
         {
            node.host = nodeText;
         }
      }
      else
      {
         // regexes for different types of addresses
         boost::regex reHost("([^:]+)(:\\d+)?");
         boost::regex reIP("(\\d+\\.\\d+\\.\\d+\\.\\d+)(:\\d+)?");

         // look for ip first
         boost::smatch matches;

         if (boost::regex_match(nodeText, matches, reIP))
         {
            // ip and host are the same in this case
            node.host = matches[1];
            node.ip = matches[1];
            if (matches[2].matched)
               node.port = std::string(matches[2]).substr(1);
         }
         // now look for host
         else if (boost::regex_match(nodeText, matches, reHost))
         {
            // get the host and port
            node.host = matches[1];
            if (matches[2].matched)
               node.port = std::string(matches[2]).substr(1);
         }
      }
   }

   if (node.port.empty())
      getDefaultPort(cluster, &node.port);

   if (node.ip.empty())
   {
      // do a DNS lookup on it so we can route traffic to/from the node
      // without incurring a lookup every time
      resolveIp(&node, "Failed to resolve load balanced cluster node");
   }

   node.id = std::to_string(id);
   node.clusterId = cluster.id;
   node.lastSeen =
       date_time::format(boost::posix_time::microsec_clock::universal_time(),
                         date_time::kIso8601Format);

   return node;
}

void resolveNodeLastSeen(Node* pNode)
{
   pNode->lastSeen =
       date_time::format(boost::posix_time::microsec_clock::universal_time(),
                         date_time::kIso8601Format);
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
