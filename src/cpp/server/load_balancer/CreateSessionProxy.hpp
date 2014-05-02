/*
 * CreateSessionProxy.hpp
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

#ifndef SERVER_LOAD_BALANCER_CREATE_SESSION_PROXY_HPP
#define SERVER_LOAD_BALANCER_CREATE_SESSION_PROXY_HPP

#include <string>
#include <vector>

#include <boost/bind.hpp>
#include <boost/utility.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/enable_shared_from_this.hpp>

#include <core/http/AsyncConnection.hpp>
#include <core/http/Header.hpp>

#include <server/ServerConstants.hpp>

#include "Common.hpp"
#include "NodeStatus.hpp"

namespace server {
namespace load_balancer {

class CreateSessionProxy :
         boost::noncopyable,
         public boost::enable_shared_from_this<CreateSessionProxy>
{
public:
   static void start(
                const std::string& username,
                boost::shared_ptr<core::http::AsyncConnection> ptrConnection);

private:
   CreateSessionProxy(
                const std::string& username,
                boost::shared_ptr<core::http::AsyncConnection> ptrConnection);

private:

   void discoverNodeStatus();

   void handleNodeStatus(std::vector<NodeStatus> nodeStatus);

   template <typename ClientType>
   void proxyRequest(ClientType pClient)
   {
      // assign request
      core::http::Headers headers;
      headers.push_back(viaHeader(ptrConnection_->request()));
      pClient->request().assign(ptrConnection_->request(), headers);

      // execute
      pClient->execute(
         boost::bind(&CreateSessionProxy::writeResponse,
                     CreateSessionProxy::shared_from_this(),
                     _1,
                     boost::static_pointer_cast<core::http::Socket>(pClient)),
         boost::bind(&CreateSessionProxy::writeError,
                     CreateSessionProxy::shared_from_this(),
                     _1));
   }

   void writeResponse(
         const core::http::Response& response,
         boost::shared_ptr<core::http::Socket> ptrDownstreamSocket);
   void writeError(const core::Error& error);

private:
   const std::string username_;
   boost::shared_ptr<core::http::AsyncConnection> ptrConnection_;
};


} // namespace load_balancer
} // namespace server

#endif // SERVER_LOAD_BALANCER_CREATE_SESSION_PROXY_HPP

