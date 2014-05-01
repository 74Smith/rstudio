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
   std::string node = config().nodes()[0];

   // split into address and port
   std::string address, port;
   if (!parseNode(node, &address, &port))
   {
      ptrConnection_->response().setError(http::status::InternalServerError,
                                         "Invalid node address");
      ptrConnection_->writeResponse();

      return;
   }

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

void CreateSessionProxy::writeResponse(const http::Response& response)
{
   // if this establishes a new route then write it
   std::string route = connectionRoute(ptrConnection_);
   if (route != config().localNode())
   {
      // make a copy of the response so we can add the route cookie
      http::Response responseWithRoute;
      responseWithRoute.assign(response);
      using namespace auth;
      secure_cookie::set(kRouteCookie,
                         config().localNode(),
                         ptrConnection_->request(),
                         boost::posix_time::hours(24 * 365),
                         "/",
                         &responseWithRoute);

      ptrConnection_->writeResponse(responseWithRoute);
   }
   else
   {
      ptrConnection_->writeResponse(response);
   }
}

void CreateSessionProxy::writeError(const core::Error& error)
{
   ptrConnection_->writeError(error);

   if (!http::isConnectionTerminatedError(error))
      LOG_ERROR(error);
}



} // namespace load_balancer
} // namespace server
