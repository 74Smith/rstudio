/*
 * ExistingSessionProxy.cpp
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

#include "ExistingSessionProxy.hpp"

#include <core/Error.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace core;

namespace server {
namespace load_balancer {

void ExistingSessionProxy::start(
                const std::vector<std::string>& nodes,
                boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                ProxyFailedHandler onFailed)
{
   boost::shared_ptr<ExistingSessionProxy> pProxy(
            new ExistingSessionProxy(nodes, ptrConnection, onFailed));
   pProxy->tryNextNode();
}


void ExistingSessionProxy::tryNextNode()
{
   if (!nodes_.empty())
   {
      // pop the first node off the list
      std::string node = nodes_.front();
      nodes_.erase(nodes_.begin());

      // split into address and port
      std::string address, port;
      if (!parseNode(node, &address, &port))
      {
         onFailed_(ptrConnection_);
         return;
      }

      // proxy the request
      if (getServerBoolOption(kSslEnabled))
      {
         boost::shared_ptr<http::TcpIpAsyncClientSsl> pClient(
               new http::TcpIpAsyncClientSsl(ptrConnection_->ioService(),
                                             address, port, false));
         proxyRequest(pClient);
      }
      else
      {
         boost::shared_ptr<http::TcpIpAsyncClient> pClient(
               new http::TcpIpAsyncClient(ptrConnection_->ioService(),
                                          address, port));
         proxyRequest(pClient);
      }
   }
   else
   {
      // calling the continuation indicates that work still needs to be
      // done to find a node -- this effectively ends the the lifetime
      // of this object (since nothing was done to retain it)
      onFailed_(ptrConnection_);
   }
}

void ExistingSessionProxy::responseHandler(const http::Response& response)
{
   if (response.statusCode() == http::status::ServiceUnavailable)
   {
      tryNextNode();
   }
   else
   {
      // our work is done -- write the response and allow this object to die
      writeResponseWithRoute(response, ptrConnection_);
   }
}

// this is a communication error between this node and another node
// in the cluster -- this could indicate a problem with the target
// node so move on and try to find another node
void ExistingSessionProxy::errorHandler(const Error& error)
{
   tryNextNode();

   if (!http::isConnectionTerminatedError(error))
      LOG_ERROR(error);
}

} // namespace load_balancer
} // namespace server
