/*
 * Common.hpp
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

#ifndef SERVER_LOAD_BALANCER_COMMON_HPP
#define SERVER_LOAD_BALANCER_COMMON_HPP

#define kViaHeader             "Via"
#define kViaHeaderValue        "1.1 RStudio"
#define kRouteCookie           "session-route"

#include <string>

#include <boost/shared_ptr.hpp>

#include <core/http/AsyncConnection.hpp>
#include <core/http/AsyncClient.hpp>

namespace core {
namespace http {
   class Header;
   class Request;
   class Response;
}
}

typedef boost::function<void(
  const core::http::Response&,
  boost::shared_ptr<core::http::Socket> pDownstreamSocket)> NodeResponseHandler;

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


core::http::Header viaHeader(const core::http::Request& request);

Node connectionRoute(
            boost::shared_ptr<core::http::AsyncConnection> ptrConnection);

void writeProxyResponse(
         const core::http::Response& response,
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
         boost::shared_ptr<core::http::Socket> ptrDownstreamSocket);

void maybeLogError(const core::http::Request& request, core::Error error);


void sendRequest(boost::asio::io_service& ioService,
                 const Node& node,
                 const core::http::Request& request,
                 const core::http::Headers & extraHeaders,
                 const NodeResponseHandler& responseHandler,
                 const core::http::ErrorHandler& errorHandler);

} // namespace load_balancer
} // namespace server

#endif // SERVER_LOAD_BALANCER_COMMON_HPP

