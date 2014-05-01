/*
 * CreateSessionProxy.cpp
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

#include "CreateSessionProxy.hpp"

#include <core/Error.hpp>

#include <server/auth/ServerSecureCookie.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include "Common.hpp"
#include "Config.hpp"
#include "TcpIpClients.hpp"

using namespace core;

namespace server {
namespace load_balancer {

void CreateSessionProxy::start(
             const std::string& username,
             boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   boost::shared_ptr<CreateSessionProxy> pProxy(
                     new CreateSessionProxy(username, ptrConnection));
   pProxy->start();
}

CreateSessionProxy::CreateSessionProxy(
             const std::string& username,
             boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
   : username_(username),
     ptrConnection_(ptrConnection)
{
}


void CreateSessionProxy::start()
{
   // determine which node to proxy to (take the first one for now)
   Node node = config().nodes()[0];

   if (getServerBoolOption(kSslEnabled))
   {
      boost::shared_ptr<TcpIpProxyAsyncClientSsl> pClient(
            new TcpIpProxyAsyncClientSsl(ptrConnection_->ioService(),
                                         node.address, node.port));
      proxyRequest(pClient);
   }
   else
   {
      boost::shared_ptr<TcpIpProxyAsyncClient> pClient(
            new TcpIpProxyAsyncClient(ptrConnection_->ioService(),
                                      node.address, node.port));
      proxyRequest(pClient);
   }
}

void CreateSessionProxy::writeResponse(
            const http::Response& response,
            boost::shared_ptr<http::Socket> ptrDownstreamSocket)
{
   writeProxyResponse(response, ptrConnection_, ptrDownstreamSocket);
}

void CreateSessionProxy::writeError(const core::Error& error)
{
   ptrConnection_->writeError(error);

   if (!http::isConnectionTerminatedError(error))
      LOG_ERROR(error);
}



} // namespace load_balancer
} // namespace server
