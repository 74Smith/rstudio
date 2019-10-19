/*
 * NodeResolver.cpp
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

#include "NodeResolver.hpp"

#include <boost/regex.hpp>
#include <boost/asio.hpp>

#include <shared_core/Error.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace load_balancer {

namespace {

} // anonymous namespace

Node resolveNode(const std::string& nodeText,
                 const std::string& defaultWwwPort)
{
   Node node;

   // regexes for different types of addresses
   boost::regex reHost("([^:]+)(:\\d+)?");
   boost::regex reIP("(\\d+\\.\\d+\\.\\d+\\.\\d+)(:\\d+)?");

   // look for ip first
   boost::smatch matches ;
   if (boost::regex_match(nodeText, matches, reIP))
   {
      node.address = matches[1];
      if (matches.length() == 3)
         node.port = std::string(matches[2]).substr(1);
      else
         node.port = defaultWwwPort;
   }
   // now look for host
   else if (boost::regex_match(nodeText, matches, reHost))
   {
      // get the address and port
      std::string address = matches[1];
      std::string port;
      if (matches.length() == 3)
        port = std::string(matches[2]).substr(1);
      else
        port = defaultWwwPort;

      // do a DNS lookup on it
      using namespace boost::asio::ip;
      boost::asio::io_service ioService;
      tcp::resolver resolver(ioService);
      tcp::resolver::query query(tcp::v4(), address, port);
      boost::system::error_code ec;
      tcp::resolver::iterator it = resolver.resolve(query, ec);
      if (ec)
      {
         Error error = Error(ec, ERROR_LOCATION);
         error.addProperty("address", address);
         error.addProperty("port", port);
         LOG_ERROR(error);
      }
      else if (it == tcp::resolver::iterator())
      {
         Error error = systemError(boost::system::errc::bad_address,
                                   "Failed to find host " + address,
                                   ERROR_LOCATION);
         LOG_ERROR(error);
      }
      else
      {
         boost::system::error_code ec;
         std::string endpointAddress = it->endpoint().address().to_string(ec);
         if (ec)
         {
            Error error = Error(ec, ERROR_LOCATION);
            error.addProperty("address", address);
            error.addProperty("port", port);
            LOG_ERROR(error);
         }
         else
         {
            node.address = endpointAddress;
            node.port = port;
         }
      }
   }

   return node;
}


} // namespace load_balancer
} // namespace server
} // namespace rstudio
