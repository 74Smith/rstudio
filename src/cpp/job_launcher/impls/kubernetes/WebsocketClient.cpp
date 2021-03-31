/*
 * WebsocketClient.cpp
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

#include "WebsocketClient.hpp"

#include <core/Log.hpp>
#include <core/http/BoostAsioSsl.hpp>
#include <core/http/URL.hpp>

#include <launcher/Util.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

using namespace core;

template <bool ssl>
WebsocketClient<ssl>::WebsocketClient(boost::asio::io_service& ioService,
                                      const std::string& url,
                                      const core::http::Headers& requestHeaders,
                                      bool verify,
                                      const std::string& certificateAuthority) :
   ioService_(ioService),
   url_(url),
   requestHeaders_(requestHeaders),
   verify_(verify),
   certificateAuthority_(certificateAuthority),
   open_(false)
{
}

template <bool ssl>
void WebsocketClient<ssl>::close()
{
   // only close if we have an open connection handle and client
   if (pConnectionHandle_ && pClient_)
   {
      pClient_->close(*pConnectionHandle_, websocketpp::close::status::normal, "");
   }
}

template <bool ssl>
void WebsocketClient<ssl>::cleanup()
{
   // free the client to ensure that its closures to us are deleted
   pClient_.reset();

   // free the existing closures
   // this will prevent the closures from keeping a strong reference to this instance
   // and preventing it from being freed
   onOpen_ = WebsocketOpenHandler();
   onMessage_ = WebsocketMessageHandler();
   onError_ = WebsocketErrorHandler();
   onClose_ = WebsocketCloseHandler();
}

template <bool ssl>
void WebsocketClient<ssl>::onMessage(websocketpp::connection_hdl hdl, MessagePtr msg)
{
   // save a ptr to our connection handle if we haven't yet
   if (!pConnectionHandle_)
   {
      pConnectionHandle_.reset(new websocketpp::connection_hdl(hdl));
   }

   onMessage_(msg->get_payload());
}

template <bool ssl>
void WebsocketClient<ssl>::onOpen(websocketpp::connection_hdl hdl)
{
   open_ = true;

   if (onOpen_)
      onOpen_();
}

template <bool ssl>
void WebsocketClient<ssl>::onClose(websocketpp::connection_hdl hdl)
{
   if (!open_)
   {
      typename ClientType::connection_ptr connection = pClient_->get_con_from_hdl(hdl);

      onError_(systemError(connection->get_ec().value(),
                           "Connection closed before it was successfully opened: " +
                              connection->get_ec().message(),
                           ERROR_LOCATION));
   }
   else
   {
      onClose_();
   }

   cleanup();
}

template <bool ssl>
void WebsocketClient<ssl>::onFail(websocketpp::connection_hdl hdl)
{
   typename ClientType::connection_ptr connection = pClient_->get_con_from_hdl(hdl);

   onError_(systemError(connection->get_ec().value(),
                        "Failed to establish websocket connection: " + connection->get_ec().message(),
                        ERROR_LOCATION));

   cleanup();
}

template <bool ssl>
Error WebsocketClient<ssl>::write(const std::string& data)
{
   if (pClient_ && pConnectionHandle_)
   {
      websocketpp::lib::error_code ec;
      pClient_->send(*pConnectionHandle_, data, websocketpp::frame::opcode::BINARY, ec);

      if (ec)
      {
         return systemError(ec.value(), ERROR_LOCATION);
      }
   }

   return Success();
}

template <>
void WebsocketClient<true>::initTls()
{
   pClient_->set_tls_init_handler(websocketpp::lib::bind(&WebsocketClient::initContext,
                                                         this->shared_from_this(),
                                                         websocketpp::lib::placeholders::_1));
   pClient_->set_socket_init_handler(websocketpp::lib::bind(&WebsocketClient::initSocket,
                                                            this->shared_from_this(),
                                                            websocketpp::lib::placeholders::_1,
                                                            websocketpp::lib::placeholders::_2));
}

template <>
void WebsocketClient<false>::initTls()
{
   // no tls - do nothing
}

template <bool ssl>
websocketpp::lib::shared_ptr<boost::asio::ssl::context> WebsocketClient<ssl>::initContext(websocketpp::connection_hdl hdl)
{
   auto ctx = websocketpp::lib::make_shared<boost::asio::ssl::context>(
            boost::asio::ssl::context::sslv23_client);

   if (verify_)
   {
      ctx->set_default_verify_paths();
      ctx->set_verify_mode(boost::asio::ssl::context::verify_peer);

      if (!certificateAuthority_.empty())
      {
         util::debugLog([&]() { return "Using certificate authority for Websocket URL " + url_; });
         boost::asio::const_buffer buff(certificateAuthority_.data(), certificateAuthority_.size());
         boost::system::error_code ec;
         ctx->add_certificate_authority(buff, ec);
         if (ec)
            LOG_ERROR(Error(ec, ERROR_LOCATION));
      }
   }
   else
   {
      util::debugLog([&]() { return "Disabling certificate verification for Websocket URL " + url_; });
      ctx->set_verify_mode(boost::asio::ssl::context::verify_none);
   }

   return ctx;
}

template <bool ssl>
void WebsocketClient<ssl>::initSocket(websocketpp::connection_hdl,
                                      boost::asio::ssl::stream<boost::asio::ip::tcp::socket>& ssl_stream)
{
   // TLS v1.3 requires that the SNI be set
   // note - this is done automatically by websocketpp starting in version 0.6.0
   // consider upgrading
   std::string hostname = core::http::URL(url_).hostname();
   util::debugLog([&]() { return "Setting SNI hostname to " + hostname + " for Websocket URL " + url_; });
   if (!SSL_set_tlsext_host_name(ssl_stream.native_handle(), hostname.c_str()))
   {
      boost::system::error_code ec{ static_cast<int>(::ERR_get_error()), boost::asio::error::get_ssl_category() };
      LOG_ERROR(Error(ec, ERROR_LOCATION));
   }
}

template <bool ssl>
void WebsocketClient<ssl>::execute(const WebsocketOpenHandler& onOpen,
                                   const WebsocketMessageHandler& onMessage,
                                   const WebsocketCloseHandler& onClose,
                                   const WebsocketErrorHandler& onError)
{
   http::URL url(url_);

   if (!url.isValid())
   {
      onError(systemError(boost::system::errc::invalid_argument,
                          "URL is invalid",
                          ERROR_LOCATION));
      return;
   }

   if (!http::containsHeader(requestHeaders_, "Host"))
   {
      requestHeaders_.emplace_back("Host", url.host());
   }

   // create websocketpp client
   pClient_.reset(new ClientType());
   pClient_->init_asio(&ioService_);
   pClient_->clear_access_channels(websocketpp::log::alevel::all);
   pClient_->set_message_handler(websocketpp::lib::bind(
                                    &WebsocketClient::onMessage,
                                    this->shared_from_this(),
                                    websocketpp::lib::placeholders::_1,
                                    websocketpp::lib::placeholders::_2));
   pClient_->set_open_handler(websocketpp::lib::bind(
                                 &WebsocketClient::onOpen,
                                 this->shared_from_this(),
                                 websocketpp::lib::placeholders::_1));
   pClient_->set_close_handler(websocketpp::lib::bind(
                                  &WebsocketClient::onClose,
                                  this->shared_from_this(),
                                  websocketpp::lib::placeholders::_1));
   pClient_->set_fail_handler(websocketpp::lib::bind(
                                 &WebsocketClient::onClose,
                                 this->shared_from_this(),
                                 websocketpp::lib::placeholders::_1));

   // init tls (if needed)
   // handled by template specialization
   initTls();

   websocketpp::lib::error_code ec;
   typename ClientType::connection_ptr connection = pClient_->get_connection(url_, ec);
   if (ec)
   {
      onError(systemError(ec.value(), ERROR_LOCATION));
   }

   // append request headers
   for (const http::Header& header : requestHeaders_)
   {
      connection->append_header(header.name, header.value);
   }

   onOpen_ = onOpen;
   onMessage_ = onMessage;
   onClose_ = onClose;
   onError_ = onError;

   pClient_->connect(connection);
}

template class WebsocketClient<true>;
template class WebsocketClient<false>;

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
