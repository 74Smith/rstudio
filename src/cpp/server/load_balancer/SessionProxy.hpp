/*
 * SessionProxy.hpp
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

#ifndef SERVER_LOAD_BALANCER_SESSION_PROXY_HPP
#define SERVER_LOAD_BALANCER_SESSION_PROXY_HPP

#include <string>
#include <vector>

#include <boost/bind/bind.hpp>
#include <boost/utility.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/enable_shared_from_this.hpp>

#include <core/http/Header.hpp>
#include <core/http/Socket.hpp>
#include <core/http/AsyncConnection.hpp>

#include <server_core/http/ConnectionContext.hpp>

#include <server/ServerConstants.hpp>
#include <server/session/ServerSessionProxy.hpp>

#include <server/load_balancer/Node.hpp>
#include <server/load_balancer/Config.hpp>

namespace rstudio {
namespace server {
namespace load_balancer {

typedef boost::function<void()> ProxyFailedHandler;

typedef boost::function<void()> ProxyRejectedHandler;

class SessionProxy :
         boost::noncopyable,
         public boost::enable_shared_from_this<SessionProxy>
{
public:
   static void start(
         const std::vector<Node>& nodes,
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
         boost::shared_ptr<core::http::Request> pRequest,
         const core::http::Headers& extraHeaders,
         const bool setRouteCookie,
         ProxyRejectedHandler onRejected,
         ProxyFailedHandler onFailed,
         const session_proxy::ClientHandler& clientHandler = session_proxy::ClientHandler());

public:
    virtual ~SessionProxy() {}

private:
   SessionProxy(
         const std::vector<Node>& nodes,
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
         boost::shared_ptr<core::http::Request> pRequest,
         const core::http::Headers& extraHeaders,
         const bool setRouteCookie,
         ProxyRejectedHandler onRejected,
         ProxyFailedHandler onFailed,
         const session_proxy::ClientHandler& clientHandler)
      : nodes_(nodes),
        ptrConnection_(ptrConnection),
        pRequest_(pRequest),
        extraHeaders_(extraHeaders),
        setRouteCookie_(setRouteCookie),
        onRejected_(onRejected),
        onFailed_(onFailed),
        clientHandler_(clientHandler)
   {
   }

   void tryNextNode();

   void responseHandler(
            const core::http::Response& response,
            boost::weak_ptr<core::http::Socket> ptrDownstreamSocket);
   void errorHandler(const core::Error& error);

   void writeProxyResponse(
            const core::http::Response& response,
            boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
            boost::shared_ptr<core::http::Request> pRequest,
            boost::weak_ptr<core::http::Socket> ptrDownstreamSocket);

private:
   std::vector<Node> nodes_;
   boost::shared_ptr<core::http::AsyncConnection> ptrConnection_;
   boost::shared_ptr<core::http::Request> pRequest_;
   core::http::Headers extraHeaders_;
   const bool setRouteCookie_;
   Node origRoute_;
   Node handledBy_;
   bool tryNextOn503_;
   ProxyRejectedHandler onRejected_;
   ProxyFailedHandler onFailed_;
   session_proxy::ClientHandler clientHandler_;
};


} // namespace load_balancer
} // namespace server
} // namespace rstudio

#endif // SERVER_LOAD_BALANCER_SESSION_PROXY_HPP

