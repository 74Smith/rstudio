/*
 * ExistingSessionProxy.hpp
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

#ifndef SERVER_LOAD_BALANCER_EXISTING_SESSION_PROXY_HPP
#define SERVER_LOAD_BALANCER_EXISTING_SESSION_PROXY_HPP

#include <string>
#include <vector>

#include <boost/bind.hpp>
#include <boost/utility.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/enable_shared_from_this.hpp>

#include <core/http/Header.hpp>
#include <core/http/Socket.hpp>
#include <core/http/AsyncConnection.hpp>

#include <server/ServerConstants.hpp>

#include "Common.hpp"
#include "Config.hpp"

namespace server {
namespace load_balancer {

typedef boost::function<void(
    boost::shared_ptr<core::http::AsyncConnection>)> ProxyFailedHandler;

class ExistingSessionProxy :
         boost::noncopyable,
         public boost::enable_shared_from_this<ExistingSessionProxy>
{
public:
   static void start(
                  const std::vector<Node>& nodes,
                  boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                  ProxyFailedHandler onFailed);

private:
   ExistingSessionProxy(
                const std::vector<Node>& nodes,
                boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                ProxyFailedHandler onFailed)
      : nodes_(nodes),
        ptrConnection_(ptrConnection),
        onFailed_(onFailed)
   {
   }

   void tryNextNode();

   template <typename ClientType>
   void proxyRequest(ClientType pClient)
   {
      // define special headers
      core::http::Headers headers;
      headers.push_back(core::http::Header(kRStudioSessionRequiredHeader, "1"));
      headers.push_back(viaHeader(ptrConnection_->request()));

      // assign and execute the request
      pClient->request().assign(ptrConnection_->request(), headers);
      pClient->execute(
        boost::bind(&ExistingSessionProxy::responseHandler,
                    ExistingSessionProxy::shared_from_this(),
                    _1,
                    boost::static_pointer_cast<core::http::Socket>(pClient)),
        boost::bind(&ExistingSessionProxy::errorHandler,
                    ExistingSessionProxy::shared_from_this(),
                    _1));
   }

   void responseHandler(
            const core::http::Response& response,
            boost::shared_ptr<core::http::Socket> ptrDownstreamSocket);
   void errorHandler(const core::Error& error);


private:
   std::vector<Node> nodes_;
   boost::shared_ptr<core::http::AsyncConnection> ptrConnection_;
   ProxyFailedHandler onFailed_;
};


} // namespace load_balancer
} // namespace server

#endif // SERVER_LOAD_BALANCER_EXISTING_SESSION_PROXY_HPP

