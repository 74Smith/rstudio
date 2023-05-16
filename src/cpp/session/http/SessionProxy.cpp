/*
 * SessionProxy.cpp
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

#include <core/http/AsyncConnection.hpp>
#include <core/http/SocketProxy.hpp>
#include <core/http/TcpIpAsyncServer.hpp>
#include <core/http/SslAsyncServer.hpp>
#include <core/system/Environment.hpp>

#include <server_core/http/LocalhostAsyncClient.hpp>

#include <session/SessionConstants.hpp>
#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionPersistentState.hpp>
#include <session/http/SessionProxy.hpp>
#include <session/http/SessionAndProxyPorts.hpp>

#include "SessionHttpConnectionImpl.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace session {
namespace session_proxy {

namespace {

class SessionProxy : public boost::noncopyable
{
public:
   SessionProxy() = default;

   Error start()
   {
      std::string certKey = options().getOverlayOption(kSessionSslCertKeyOption);

      bool useSsl = !certKey.empty();
      if (useSsl)
      {
         pServer_.reset(new http::SslAsyncServer("Session proxy https", std::string()));
      }
      else
      {
         pServer_.reset(new http::TcpIpAsyncServer("Session proxy"));
      }

      pServer_->setRequestFilter(boost::bind(&SessionProxy::rootPathRequestFilter, this, _1, _2, _3));
      pServer_->setDefaultHandler(boost::bind(&SessionProxy::handleConnection, this, _1));

      // reuse the port we were bound to before restart if specified - this is done
      // to enable smooth session restarts for launcher sessions
      std::string bindPort = options().getOverlayOption(kSessionProxyPort);
      if (bindPort == "0" && options().wwwReusePorts())
      {
         std::string reusedPort = persistentState().reusedSessionProxyPort();
         if (!reusedPort.empty())
            bindPort = reusedPort;
      }

      Error error;
      if (bindPort == "0" && options().sessionPortRange())
      {
         error = proxy_ports::restrictedPort(options().sessionPortRange().get(), &bindPort);
         if (error)
            return error;
      }

      if (useSsl)
         error = boost::static_pointer_cast<http::SslAsyncServer>(pServer_)->init(
                  "0.0.0.0", bindPort, FilePath(options().getOverlayOption(kSessionSslCertOption)), FilePath(certKey));
      else
         error = boost::static_pointer_cast<http::TcpIpAsyncServer>(pServer_)->init("0.0.0.0", bindPort);
      if (error)
         return error;

      error = pServer_->run();
      if (error)
         return error;

      std::string boundPort = safe_convert::numberToString(pServer_->localEndpoint().port());
      if (useSsl)
         std::cout << "Session proxy listening on " << boundPort << " https" << std::endl;
      else
         std::cout << "Session proxy listening on " << boundPort << std::endl;

      // save the bound port for possible session relaunches - launcher sessions
      // need to rebind to the same port
      persistentState().setReusedSessionProxyPort(boundPort);

      return Success();
   }

private:
   void rootPathRequestFilter(
            boost::asio::io_service& ioService,
            http::Request* pRequest,
            http::RequestFilterContinuation continuation)
   {
      // for all requests, be sure to inject the configured root path
      pRequest->setRootPath(options().rootPath());
      continuation(boost::shared_ptr<http::Response>());
   }

   void handleConnection(boost::shared_ptr<http::AsyncConnection> ptrConnection)
   {
      const http::Request& request = ptrConnection->request();

      std::string proxyPort = request.headerValue(kRStudioSessionProxyPort);
      if (proxyPort.empty())
      {
         // cannot proxy if we don't know the port - close the connection
         LOG_ERROR_MESSAGE("Received proxy request with no port for URI " +
                           request.uri() + " - closing connection");
         ptrConnection->close();
         return;
      }

      // create async tcp/ip client and assign request
      boost::shared_ptr<http::IAsyncClient> pClient(
         new server_core::http::LocalhostAsyncClient(ptrConnection->ioService(), "localhost", proxyPort));
      pClient->request().assign(request);

      // update the host for the request
      pClient->request().setHost("localhost:" + proxyPort);

      // execute request
      pClient->execute(
               boost::bind(&SessionProxy::handleLocalhostResponse, this, ptrConnection, pClient, proxyPort, _1),
               boost::bind(&SessionProxy::handleLocalhostError, this, ptrConnection, _1));
   }

private:

   void handleLocalhostResponse(boost::shared_ptr<http::AsyncConnection> ptrConnection,
                                boost::shared_ptr<http::IAsyncClient> ptrLocalhost,
                                const std::string& port,
                                const http::Response& response)
   {
      // check for upgrade to websockets
      if (response.statusCode() == http::status::SwitchingProtocols)
      {
         // write the response but don't close the connection
         ptrConnection->writeResponse(response, false);

         // cast to generic socket types
         boost::shared_ptr<http::Socket> ptrClient =
            boost::static_pointer_cast<http::Socket>(ptrConnection);
         boost::shared_ptr<http::Socket> ptrServer =
            boost::static_pointer_cast<http::Socket>(ptrLocalhost);

         // connect the sockets
         http::SocketProxy::create(ptrClient, ptrServer);
      }
      else
      {
         if (response.headerValue(core::http::kTransferEncoding) == core::http::kChunkedTransferEncoding)
         {
            // Even if the response from upstream is "Transfer-Encoding: chunked",
            // our response to the client is no longer chunked; the AsyncClient
            // parses and consumes the chunk lengths. Therefore, remove the
            // Transfer-Encoding header and set the content length, to reflect
            // that the body will come all at once.
            //
            // TODO: Determine what happens when the Transfer-Encoding is both
            // chunked and something else ("gzip, chunked" or "chunked, gzip").
            // TODO: What other hop-by-hop response headers are we not removing
            // but should?
            http::Response response1;
            response1.assign(response);
            response1.removeHeader("Transfer-Encoding");
            response1.setContentLength(response.body().size());
            ptrConnection->writeResponse(response1);
         } else {
            ptrConnection->writeResponse(response);
         }
      }
   }

   void handleLocalhostError(boost::shared_ptr<http::AsyncConnection> ptrConnection,
                             const Error& error)
   {
      LOG_ERROR(error);
      ptrConnection->writeError(error);
   }

   boost::shared_ptr<http::AsyncServerImpl<boost::asio::ip::tcp>> pServer_;
};

static SessionProxy* s_sessionProxy;

}  // anonymous namespace


Error initialize()
{
   if (!options().getBoolOverlayOption(kSessionProxyEnabled))
      return Success();

   s_sessionProxy = new SessionProxy();
   return s_sessionProxy->start();
}

} // namespace session_proxy
} // namespace session
} // namespace rstudio

