/*
 * NodeResolver.cpp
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

#include "NodeResolver.hpp"

#include <boost/asio.hpp>
#include <boost/regex.hpp>

#include <core/DateTime.hpp>
#include <core/Log.hpp>
#include <core/Random.hpp>

#include <shared_core/Error.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include <server_core/http/SecureCookie.hpp>

#include "CityHash.hpp"

using namespace rstudio::core;

namespace rstudio
{
namespace server
{
namespace load_balancer
{

namespace
{

} // anonymous namespace

Cluster resolveCluster(bool sslEnabled, bool verifySslCerts)
{
   Cluster cluster;
   cluster.id = "1";
   uint64 hash = CityHash64(http::secure_cookie::getKey().data(),
                            http::secure_cookie::getKey().length());
   cluster.keyHash = std::to_string(hash);
   cluster.protocol = sslEnabled
                          ? (verifySslCerts ? ClusterProtocol::HttpsNoVerify
                                            : ClusterProtocol::Https)
                          : ClusterProtocol::Http;

   LOG_DEBUG_MESSAGE("Resolved Cluster with the following data");
   LOG_DEBUG_MESSAGE("id >" + cluster.id + "<");
   LOG_DEBUG_MESSAGE("keyHash >" + cluster.keyHash + "<");
   LOG_DEBUG_MESSAGE("protocol >" + cluster.getProtocolAsString() + "<");

   return cluster;
}

void getDefaultPort(const Cluster& cluster, std::string* pPort)
{
   *pPort = server::options().wwwPort(cluster.protocol != ClusterProtocol::Http);
}

Error getDefaultHost(const Cluster& cluster, std::string* pHost, std::string* pIpv4)
{
   *pHost = server::options().wwwAddress();
   if (*pHost == "0.0.0.0")
   {
      std::vector<core::system::posix::IpAddress> addresses;
      Error error = core::system::ipAddresses(&addresses);
      if (error)
      {
         error.addProperty("description",
                           "Could not resolve host from IP address");
         return error;
      }

      // If the ip address isn't specified, we use a non-local ipv4 address
      for (const core::system::posix::IpAddress& ip : addresses)
      {
         boost::system::error_code ec;
         boost::asio::ip::address address = boost::asio::ip::address::from_string(ip.Address);
         if (address.is_v4() && !address.is_loopback())
         {
            LOG_INFO_MESSAGE("Found host address");
            *pHost = ip.Address;
         }
      }

   }
   return Success();
}

void resolveIpv4(Node* pNode)
{
   using namespace boost::asio::ip;
   boost::asio::io_service ioService;
   tcp::resolver resolver(ioService);
   tcp::resolver::query query(tcp::v4(), pNode->host, pNode->port);
   boost::system::error_code ec;
   tcp::resolver::iterator it = resolver.resolve(query, ec);
   if (ec)
   {
      pNode->dbStatus = DbNodeStatus::FailedToResolve;

      Error error = Error(ec, ERROR_LOCATION);
      error.addProperty("host", pNode->host);
      error.addProperty("port", pNode->port);
      LOG_ERROR(error);
   }
   else if (it == tcp::resolver::iterator())
   {
      pNode->dbStatus = DbNodeStatus::FailedToResolve;
      Error error = systemError(boost::system::errc::bad_address,
                                "Failed to find host '" + pNode->host + "'",
                                ERROR_LOCATION);
      LOG_ERROR(error);
   }
   else
   {
      boost::system::error_code ec;
      std::string endpointAddress = it->endpoint().address().to_string(ec);
      if (ec)
      {
         pNode->dbStatus = DbNodeStatus::FailedToResolve;
         Error error = Error(ec, ERROR_LOCATION);
         error.addProperty("host", pNode->host);
         error.addProperty("port", pNode->port);
         LOG_ERROR(error);
      }
      else
      {
         LOG_DEBUG_MESSAGE("Resolved load-balanced host '" + pNode->host + "' to '" +
                           endpointAddress + "'");

         // Save the resolved IP
         pNode->ipv4 = endpointAddress;

         if (getServerBoolOption(kResolveLoadBalancerNodes))
         {
            // If enabled by preference, use the resolved form of the
            // address instead of the hostname. Earlier versions always
            // did this, but it's not compatible with SSL unless the
            // resolved address (IP) is in the SSL cert's CN/SAN (not
            // common).
            pNode->host = endpointAddress;
         }
      }
   }
}

// Add option to resolveNode with known host so we don't reset what we've stored
// in the DB
Node resolveNode(const Cluster& cluster, const std::string& nodeText)
{
   Node node;
   node.dbStatus = DbNodeStatus::Starting;

   if (nodeText.empty())
   {
      // resolve host before setting any variables so if we fail, an empty node
      // is returned
      Error error = getDefaultHost(cluster, &node.host, &node.ipv4);
      if (error)
      {
         node.dbStatus = DbNodeStatus::FailedToResolve;
         error.addProperty("description",
                           "Could not resolve node - unknown host.");
         LOG_ERROR(error);
         return node;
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
         node.ipv4 = matches[1];
         if (matches.length() == 3)
            node.port = std::string(matches[2]).substr(1);
      }
      // now look for host
      else if (boost::regex_match(nodeText, matches, reHost))
      {
         // get the host and port
         node.host = matches[1];
         if (matches.length() == 3)
            node.port = std::string(matches[2]).substr(1);
      }
   }

   if (node.port.empty())
      getDefaultPort(cluster, &node.port);

   if (node.ipv4.empty())
   {
      // do a DNS lookup on it so we can route traffic to/from the node
      // without incurring a lookup every time
      resolveIpv4(&node);
   }

   node.id =
       std::to_string(std::abs(core::random::uniformRandomInteger<int>()));
   node.clusterId = cluster.id;
   node.lastSeen = date_time::format(boost::posix_time::microsec_clock::universal_time(),
                                     date_time::kIso8601Format);

   LOG_DEBUG_MESSAGE("Resolved Node with the following data");
   LOG_DEBUG_MESSAGE("id >" + node.id + "<");
   LOG_DEBUG_MESSAGE("cluster_id >" + node.clusterId + "<");
   LOG_DEBUG_MESSAGE("host >" + node.host + "<");
   LOG_DEBUG_MESSAGE("port >" + node.port + "<");
   LOG_DEBUG_MESSAGE("lastSeen >" + node.lastSeen + "<");
   LOG_DEBUG_MESSAGE("dbStatus >" + node.getDbStatus() + "<");
   return node;
}

void resolveNodeLastSeen(Node* pNode)
{
   pNode->lastSeen = date_time::format(boost::posix_time::microsec_clock::universal_time(),
                                       date_time::kIso8601Format);
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
