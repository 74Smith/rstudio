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
                const std::vector<Node>& nodes,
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
      Node node = nodes_.front();
      nodes_.erase(nodes_.begin());

      // define special headers
      core::http::Headers headers;
      headers.push_back(core::http::Header(kRStudioSessionRequiredHeader, "1"));
      headers.push_back(viaHeader(ptrConnection_->request()));

      sendRequest(ptrConnection_->ioService(),
                  node,
                  ptrConnection_->request(),
                  headers,
                  boost::bind(&ExistingSessionProxy::responseHandler,
                              ExistingSessionProxy::shared_from_this(),
                              _1, _2),
                  boost::bind(&ExistingSessionProxy::errorHandler,
                              ExistingSessionProxy::shared_from_this(),
                              _1));
   }
   else
   {
      // calling the continuation indicates that work still needs to be
      // done to find a node -- this effectively ends the the lifetime
      // of this object (since nothing was done to retain it)
      onFailed_();
   }
}

void ExistingSessionProxy::responseHandler(
         const http::Response& response,
         boost::shared_ptr<http::Socket> ptrDownstreamSocket)
{
   if (response.statusCode() == http::status::ServiceUnavailable)
   {
      tryNextNode();
   }
   else
   {
      // our work is done -- write the response and allow this object to die
      writeProxyResponse(response, ptrConnection_, ptrDownstreamSocket);
   }
}

// this is a communication error between this node and another node
// in the cluster -- this could indicate a problem with the target
// node so move on and try to find another node
void ExistingSessionProxy::errorHandler(const Error& error)
{
   tryNextNode();

   maybeLogError(ptrConnection_->request(), error);
}

} // namespace load_balancer
} // namespace server
