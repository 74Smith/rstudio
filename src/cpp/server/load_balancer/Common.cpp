/*
 * Common.cpp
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

#include "Common.hpp"

#include <core/Log.hpp>
#include <core/Error.hpp>

#include <core/http/Header.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/SocketUtils.hpp>
#include <core/http/SocketProxy.hpp>

#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/auth/ServerSecureCookie.hpp>

#include "Config.hpp"

using namespace core;

namespace server {
namespace load_balancer {

namespace {

class TcpIpProxyAsyncClient : public core::http::TcpIpAsyncClient
{
public:
   TcpIpProxyAsyncClient(boost::asio::io_service& ioService,
                         const std::string& address,
                         const std::string& port)
      : core::http::TcpIpAsyncClient(ioService, address, port)
   {
   }

private:
   // detect when we've got the whole response and force a response and a
   // close of the socket (this is because the current version of httpuv
   // expects a close from the client end of the socket)
   virtual bool stopReadingAndRespond()
   {
      return response_.body().length() >= response_.contentLength();
   }

   // ensure that we don't close the connection when a websockets
   // upgrade is taking place
   virtual bool keepConnectionAlive()
   {
      return response_.statusCode() == core::http::status::SwitchingProtocols;
   }
};

class TcpIpProxyAsyncClientSsl : public core::http::TcpIpAsyncClientSsl
{
public:
   TcpIpProxyAsyncClientSsl(boost::asio::io_service& ioService,
                            const std::string& address,
                            const std::string& port)
      : core::http::TcpIpAsyncClientSsl(ioService, address, port, false)
   {
   }

private:
   virtual bool stopReadingAndRespond()
   {
      return response_.body().length() >= response_.contentLength();
   }
   virtual bool keepConnectionAlive()
   {
      return response_.statusCode() == core::http::status::SwitchingProtocols;
   }
};

template <typename ClientType>
void sendRequest(ClientType pClient,
                 const core::http::Request& request,
                 const core::http::Headers & extraHeaders,
                 const NodeResponseHandler& responseHandler,
                 const core::http::ErrorHandler& errorHandler)
{
   pClient->request().assign(request, extraHeaders);

   boost::shared_ptr<core::http::Socket> pDownstreamSocket =
                     boost::static_pointer_cast<core::http::Socket>(pClient);

   pClient->execute(boost::bind(responseHandler, _1, pDownstreamSocket),
                    errorHandler);
}

} // anonymous namespace

http::Header viaHeader(const http::Request& request)
{
   std::string via = request.headerValue(kViaHeader);
   if (!via.empty())
      via += ", " kViaHeaderValue;
   else
      via = kViaHeaderValue;
   return http::Header(kViaHeader, via);
}

Node connectionRoute(
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   using namespace auth;
   const http::Request& request = ptrConnection->request();
   std::string route = secure_cookie::readSecureCookie(request, kRouteCookie);
   if (!route.empty())
   {
      std::size_t colonPos = route.find(':');
      if (colonPos != std::string::npos)
      {
         return Node(route.substr(0, colonPos), route.substr(colonPos+1));
      }
      else
      {
         LOG_WARNING_MESSAGE("Invalid format for route cookie: " + route);
         return Node();
      }
   }
   else
   {
      return Node();
   }
}

void writeProxyResponse(
         const core::http::Response& response,
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
         boost::shared_ptr<http::Socket> ptrDownstreamSocket)
{
   // storage for response to write (there is some dynamism around
   // whether we need to set the route cookie)
   http::Response responseWithRoute;
   const http::Response* pResponse = NULL;

   // if this establishes a new route add the route cookie to the response
   Node route = connectionRoute(ptrConnection);
   if (route != config().localNode())
   {
      // make a copy of the response so we can add the route cookie
      responseWithRoute.assign(response);
      using namespace auth;
      secure_cookie::set(kRouteCookie,
                         config().localNode().toString(),
                         ptrConnection->request(),
                         boost::posix_time::hours(24 * 365),
                         "/",
                         &responseWithRoute);

      pResponse = &responseWithRoute;
   }
   else
   {
      pResponse = &response;
   }

   // check for websocket upgrade
   if (pResponse->statusCode() == http::status::SwitchingProtocols)
   {
      // write the response but don't close the connection
      ptrConnection->writeResponse(*pResponse, false);

      // cast to generic socket type
      boost::shared_ptr<http::Socket> ptrClient =
         boost::static_pointer_cast<http::Socket>(ptrConnection);

      // connect the sockets
      http::SocketProxy::create(ptrClient, ptrDownstreamSocket);
   }
   else
   {
      ptrConnection->writeResponse(*pResponse);
   }
}

void maybeLogError(const http::Request& request, Error error)
{
   if (!http::isConnectionTerminatedError(error))
   {
      error.addProperty("uri", request.uri());
      LOG_ERROR(error);
   }
}

void sendRequest(boost::asio::io_service& ioService,
                 const Node& node,
                 const core::http::Request& request,
                 const core::http::Headers & extraHeaders,
                 const NodeResponseHandler& responseHandler,
                 const core::http::ErrorHandler& errorHandler)
{
   if (getServerBoolOption(kSslEnabled))
   {
      boost::shared_ptr<TcpIpProxyAsyncClientSsl> pClient(
         new TcpIpProxyAsyncClientSsl(ioService, node.address, node.port));
      sendRequest(pClient,request,extraHeaders,responseHandler,errorHandler);
   }
   else
   {
      boost::shared_ptr<TcpIpProxyAsyncClient> pClient(
         new TcpIpProxyAsyncClient(ioService, node.address, node.port));
      sendRequest(pClient,request,extraHeaders,responseHandler,errorHandler);
   }
}

} // namespace load_balancer
} // namespace server
