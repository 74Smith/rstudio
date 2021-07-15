/*
 * WebsocketClient.hpp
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

#ifndef RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_WEB_SOCKET_CLIENT_HPP
#define RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_WEB_SOCKET_CLIENT_HPP

#include <atomic>
#include <type_traits>

#include <boost/function.hpp>

#include <shared_core/Error.hpp>
#include <core/http/Header.hpp>

#include <websocketpp/config/asio_client.hpp>
#include <websocketpp/client.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

typedef boost::function<void(void)> WebsocketOpenHandler;
typedef boost::function<void(const std::string& message)> WebsocketMessageHandler;
typedef boost::function<void()> WebsocketCloseHandler;
typedef boost::function<void(const core::Error&)> WebsocketErrorHandler;

class IWebsocketClient
{
public:
   virtual void close() = 0;
   virtual void execute(const WebsocketOpenHandler& onOpen,
                        const WebsocketMessageHandler& onMessage,
                        const WebsocketCloseHandler& onClose,
                        const WebsocketErrorHandler& onError) = 0;
   virtual core::Error write(const std::string& data) = 0;
};

template<bool ssl>
class WebsocketClient : public IWebsocketClient,
                        public boost::enable_shared_from_this<WebsocketClient<ssl> >
{
public:
   WebsocketClient(boost::asio::io_service& ioService,
                   const std::string& url,
                   const core::http::Headers& requestHeaders,
                   bool verify = true,
                   const std::string& certificateAuthority = std::string());

   virtual void close();
   virtual void execute(const WebsocketOpenHandler& onOpen,
                        const WebsocketMessageHandler& onMessage,
                        const WebsocketCloseHandler& onClose,
                        const WebsocketErrorHandler& onError);
   virtual core::Error write(const std::string& data);

private:
   boost::asio::io_service& ioService_;
   std::string url_;
   core::http::Headers requestHeaders_;
   bool verify_;
   std::string certificateAuthority_;

   // pointer to the websocket
   // websocketpp does everything via template, so we need to change the type
   // based on whether or not SSL is enabled
   typedef typename std::conditional<ssl,
      websocketpp::config::asio_tls_client,
      websocketpp::config::asio_client>::type ClientConfigType;
   typedef typename websocketpp::client<ClientConfigType> ClientType;

   typedef typename ClientConfigType::message_type::ptr MessagePtr;

   boost::shared_ptr<ClientType> pClient_;
   boost::shared_ptr<websocketpp::connection_hdl> pConnectionHandle_;

   std::atomic_bool open_;

   WebsocketOpenHandler onOpen_;
   WebsocketMessageHandler onMessage_;
   WebsocketCloseHandler onClose_;
   WebsocketErrorHandler onError_;

   void onOpen(websocketpp::connection_hdl hdl);
   void onClose(websocketpp::connection_hdl hdl);
   void onFail(websocketpp::connection_hdl hdl);
   void onMessage(websocketpp::connection_hdl hdl, MessagePtr msg);

   void initTls();
   websocketpp::lib::shared_ptr<boost::asio::ssl::context> initContext(websocketpp::connection_hdl hdl);
   void initSocket(websocketpp::connection_hdl,
                   boost::asio::ssl::stream<boost::asio::ip::tcp::socket>& ssl_stream);

   void cleanup();
};

typedef WebsocketClient<true>  WsClientSsl;
typedef WebsocketClient<false> WsClient;

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_WEB_SOCKET_CLIENT_HPP
