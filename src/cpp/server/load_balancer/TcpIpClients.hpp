/*
 * TcpIpClients.hpp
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

#ifndef SERVER_LOAD_BALANCER_TCP_IP_CLIENTS_HPP
#define SERVER_LOAD_BALANCER_TCP_IP_CLIENTS_HPP

#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>

namespace server {
namespace load_balancer {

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

} // namespace load_balancer
} // namespace server

#endif // SERVER_LOAD_BALANCER_TCP_IP_CLIENTS_HPP

