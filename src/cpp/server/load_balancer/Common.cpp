/*
 * Common.cpp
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

#include "Common.hpp"

#include <core/Log.hpp>
#include <shared_core/Error.hpp>
#include <core/FileSerializer.hpp>

#include <core/http/ChunkProxy.hpp>
#include <core/http/Header.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/SocketUtils.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>

#include <server_core/http/SecureCookie.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include "Config.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace load_balancer {

namespace {

class TcpIpProxyAsyncClient : public core::http::TcpIpAsyncClient
{
public:
   TcpIpProxyAsyncClient(boost::asio::io_service& ioService,
                         const std::string& address,
                         const std::string& port,
                         const boost::posix_time::time_duration& connectionTimeout)
      : core::http::TcpIpAsyncClient(ioService, address, port, connectionTimeout)
   {
   }

private:
   // detect when we've got the whole response and force a response and a
   // close of the socket (this is because the current version of httpuv
   // expects a close from the client end of the socket)
   // note that we only do this when we are not streaming with chunked encoding
   // otherwise, we would prematurely close the socket during the stream
   virtual bool stopReadingAndRespond()
   {
      return !chunkedEncoding_ &&
             (response_.body().length() >= response_.contentLength());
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
                            const std::string& port,
                            bool verifySslCerts,
                            const boost::posix_time::time_duration& connectionTimeout)
      : core::http::TcpIpAsyncClientSsl(ioService, address, port, verifySslCerts, "", connectionTimeout)
   {
   }

private:
   virtual bool stopReadingAndRespond()
   {
      return !chunkedEncoding_ &&
             (response_.body().length() >= response_.contentLength());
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
                 const core::http::ErrorHandler& errorHandler,
                 const boost::shared_ptr<http::AsyncConnection>& pClientConnection,
                 const session_proxy::ClientHandler& clientHandler)
{
   pClient->request().assign(request, extraHeaders);

   // get a weak pointer to downstream socket. we need to do this because we
   // are getting a pointer to pClient, and pClient will in turn be holding
   // on to the pointer to the downstream socket (in the responseHandler
   // closure) thus creating a circular reference. since the weak_ptr is
   // ultimately back _to_ pClient, we know it will be kept around long
   // enough for use by pClient
   boost::weak_ptr<core::http::Socket> pDownstreamSocket(
                        boost::static_pointer_cast<core::http::Socket>(pClient));

   if (pClientConnection)
   {
      boost::shared_ptr<http::ChunkProxy> chunkProxy(new http::ChunkProxy(pClientConnection));
      chunkProxy->proxy(pClient);
   }

   auto onConnect = [=]()
   {
      if (clientHandler)
      {
         clientHandler(pClient);
      }
   };

   pClient->setConnectHandler(onConnect);
   pClient->execute(boost::bind(responseHandler, _1, pDownstreamSocket),
                    errorHandler);
}

} // anonymous namespace

http::Header viaHeader(const http::Request& request)
{
   std::string via = request.headerValue(kViaHeader);
   if (!via.empty())
      via += (", " kViaHeaderValue);
   else
      via = kViaHeaderValue;
   return http::Header(kViaHeader, via);
}

Node connectionRoute(
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   const http::Request& request = ptrConnection->request();
   std::string route = core::http::secure_cookie::readSecureCookie(request, kRouteCookie);
   if (!route.empty())
   {
      std::size_t colonPos = route.find(':');
      if (colonPos != std::string::npos)
      {
         std::string nodeName = route.substr(0, colonPos);
         if (!config().isValidNode(nodeName))
         {
            LOG_WARNING_MESSAGE("Route cookie: " + nodeName + " is not in load-balancer nodes list");
            // Question: should we just ignore the route cookie referring to a host-name no longer in the list?
            //return Node();
         }
         return Node(nodeName, route.substr(colonPos+1));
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

void sendRequest(boost::asio::io_service& ioService,
                 const Node& node,
                 const core::http::Request& request,
                 const core::http::Headers & extraHeaders,
                 const NodeResponseHandler& responseHandler,
                 const core::http::ErrorHandler& errorHandler,
                 const boost::shared_ptr<core::http::AsyncConnection>& pClientConnection,
                 const session_proxy::ClientHandler& clientHandler,
                 const boost::posix_time::time_duration& connectionTimeout)
{
   if (getServerBoolOption(kSslEnabled))
   {
      boost::shared_ptr<TcpIpProxyAsyncClientSsl> pClient(
         new TcpIpProxyAsyncClientSsl(ioService, node.host, node.port, config().verifySslCerts(), connectionTimeout));
      sendRequest(pClient,request,extraHeaders,responseHandler,errorHandler,pClientConnection, clientHandler);
   }
   else
   {
      boost::shared_ptr<TcpIpProxyAsyncClient> pClient(
         new TcpIpProxyAsyncClient(ioService, node.host, node.port, connectionTimeout));
      sendRequest(pClient,request,extraHeaders,responseHandler,errorHandler,pClientConnection, clientHandler);
   }
}

void DIAGNOSTICS(const std::string& diagnostics,
                 const std::string& uri,
                 const core::r_util::SessionContext& context)
{
   Diagnostics diagnosticsType = config().diagnostics();
   if (diagnosticsType != DiagnosticsNone || log::isLogLevel(log::LogLevel::DEBUG))
   {
      std::string output = diagnostics + "\n";

      if (!uri.empty())
         output = uri + " - " + output;
      else
         output = "    " + output;

      if (!context.empty())
      {
         std::ostringstream ostr;
         ostr << context;
         output = ostr.str() + " - " + output;
      }

      if (diagnosticsType == DiagnosticsStderr)
      {
         std::cerr << output;
      }
      else if (diagnosticsType != DiagnosticsNone)
      {
         FilePath diagFile("/tmp/rstudio-load-balancer-diagnostics");
         Error error = core::appendToFile(diagFile, output);
         if (error)
            LOG_ERROR(error);
      }

      if (log::isLogLevel(log::LogLevel::DEBUG))
         LOG_DEBUG_MESSAGE(output);
   }
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
