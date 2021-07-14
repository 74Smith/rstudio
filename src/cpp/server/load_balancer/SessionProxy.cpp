/*
 * SessionProxy.cpp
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

#include "SessionProxy.hpp"

#include <shared_core/Error.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/SocketProxy.hpp>

#include <server_core/http/SecureCookie.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include "Common.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace load_balancer {

void SessionProxy::writeProxyResponse(
         const core::http::Response& response,
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
         boost::weak_ptr<core::http::Socket> ptrDownstreamSocket)
{
   // storage for response to write (there is some dynamism around
   // whether we need to set the route cookie)
   http::Response responseWithRoute;
   const http::Response* pResponse = NULL;

   // if this establishes a new route add the route cookie to the response
   if (origRoute_ != handledBy_)
   {
      if (!origRoute_.empty())
      {
         DIAGNOSTICS("Replacing old route cookie: " + origRoute_.toString() + " with new node cookie: " + handledBy_.toString(),
                     ptrConnection->request().uri());
      }
      else
      {
         DIAGNOSTICS("Setting new route cookie to " + handledBy_.toString(), ptrConnection->request().uri());
      }

      bool secureCookie = options().authCookiesForceSecure() ||
                          options().getOverlayOption("ssl-enabled") == "1" ||
                          ptrConnection->request().isSecure();

      // make a copy of the response so we can add the route cookie
      responseWithRoute.assign(response);
      core::http::secure_cookie::set(kRouteCookie,
                                     handledBy_.toString(),
                                     ptrConnection->request(),
                                     boost::posix_time::hours(24 * 365),
                                     boost::none,
                                     ptrConnection->request().rootPath(),
                                     &responseWithRoute,
                                     secureCookie,
                                     options().wwwSameSite());

      pResponse = &responseWithRoute;
   }
   else
   {
      pResponse = &response;
   }

   // check for websocket upgrade
   if (pResponse->statusCode() == http::status::SwitchingProtocols)
   {
      // write the response but don't close the connection
      ptrConnection->writeResponse(*pResponse, false);

      // cast to generic socket type
      boost::shared_ptr<http::Socket> ptrClient =
         boost::static_pointer_cast<http::Socket>(ptrConnection);

      // upgrade weak_ptr to shared_ptr. the weak_ptr was used so that
      // the pClient managing the original request could hold onto
      // a reference to "itself" as the downstream socket. by using a
      // weak_ptr we allow the pClient to properly go out of scope
      // and clean up. however, at this point if we want to maintain
      // the reference past this stack frame (the response handler
      // of the pClient) we need to upgrade the weak_ptr to a shared_ptr
      boost::shared_ptr<http::Socket> ptrDS = ptrDownstreamSocket.lock();

      // connect the sockets
      http::SocketProxy::create(ptrClient, ptrDS);
   }
   else
   {
      ptrConnection->writeResponse(*pResponse);
   }
}

namespace {

void maybeLogError(const http::Request& request, Error error)
{
   if (!http::isConnectionTerminatedError(error) &&
       !http::isConnectionUnavailableError(error))
   {
      error.addProperty("host", request.host());
      error.addProperty("uri", request.uri());
      LOG_ERROR_MESSAGE("Error communicating with another node in load balanced cluster: " + request.host() + ":" + request.uri());
      LOG_ERROR(error);
   }
   else if (log::isLogLevel(log::LogLevel::DEBUG))
      LOG_DEBUG_MESSAGE("Load balancer failed to proxy to: " + request.host() + " for request: " + request.uri() + " error: " + error.getSummary());
}

} // anonymous namespace

void SessionProxy::start(
   const std::vector<Node>& nodes,
   boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
   const core::http::Headers& extraHeaders,
   ProxyFailedHandler onFailed,
   const session_proxy::ClientHandler& clientHandler)
{
   boost::shared_ptr<SessionProxy> pProxy(new SessionProxy(
                        nodes, ptrConnection, extraHeaders, onFailed, clientHandler));
   pProxy->origRoute_ = connectionRoute(ptrConnection);
   pProxy->tryNextNode();
}


void SessionProxy::tryNextNode()
{
   try
   {
      if (!nodes_.empty())
      {
         // pop the first node off the list
         Node node = nodes_.front();
         nodes_.erase(nodes_.begin());

         // define special headers
         core::http::Headers headers = extraHeaders_;
         headers.push_back(viaHeader(ptrConnection_->request()));

         if (log::isLogLevel(log::LogLevel::DEBUG))
         {
            std::string typeStr = node == config().localNode() ? "local" : "remote";
            if (node == origRoute_)
               LOG_DEBUG_MESSAGE("- Request to " + typeStr + " node from route cookie: " + node.toString() + " for request: " + ptrConnection_->request().uri());
            else
            {
               if (handledBy_.empty())
                  LOG_DEBUG_MESSAGE("- New balanced request to " + typeStr + " node: " + node.toString() + " for request: " + ptrConnection_->request().uri());
               else
                  LOG_DEBUG_MESSAGE("- Failover request: trying next " + typeStr + " node: " + node.toString() + " for request: " + ptrConnection_->request().uri());
            }
         }

         handledBy_ = node;

         sendRequest(ptrConnection_->ioService(),
                     node,
                     ptrConnection_->request(),
                     headers,
                     boost::bind(&SessionProxy::responseHandler,
                                 SessionProxy::shared_from_this(),
                                 _1, _2),
                     boost::bind(&SessionProxy::errorHandler,
                                 SessionProxy::shared_from_this(),
                                 _1),
                     ptrConnection_,
                     clientHandler_,
                     config().connectionTimeout());
      }
      else
      {
         if (log::isLogLevel(log::LogLevel::DEBUG))
            LOG_DEBUG_MESSAGE("No more nodes to try - returning error for: " + ptrConnection_->request().uri());

         // failed to proxy to a node (this object dies after this call)
         onFailed_();
      }
   }
   catch(const std::exception& e)
   {
      LOG_ERROR_MESSAGE(std::string("Unexpected exception in tryNextNode: ") + e.what());
      onFailed_();
   }
   catch(...)
   {
      LOG_ERROR_MESSAGE("Unknown exception in tryNextNode");
      onFailed_();
   }
}

void SessionProxy::responseHandler(
         const http::Response& response,
         boost::weak_ptr<http::Socket> ptrDownstreamSocket)
{
   if (response.statusCode() == http::status::ServiceUnavailable ||
       response.body().find("Server is offline") != std::string::npos)
   {
      if (log::isLogLevel(log::LogLevel::DEBUG))
      {
         if (response.statusCode() == http::status::ServiceUnavailable)
            LOG_DEBUG_MESSAGE("Request for node received service unavailable status - trying next node");
         else
            LOG_DEBUG_MESSAGE("Request for node that is offline - trying next node");
      }
      tryNextNode();
   }
   else
   {
      // our work is done -- write the response and allow this object to die
      writeProxyResponse(response, ptrConnection_, ptrDownstreamSocket);

      if (log::isLogLevel(log::LogLevel::DEBUG))
         LOG_DEBUG_MESSAGE("-- sent load balanced proxy response for: " + ptrConnection_->request().uri() + " code: " + safe_convert::numberToString(response.statusCode()));

   }
}

// this is a communication error between this node and another node
// in the cluster -- this could indicate a problem with the target
// node so move on and try to find another node
void SessionProxy::errorHandler(const Error& error)
{
   if (log::isLogLevel(log::LogLevel::DEBUG))
      LOG_DEBUG_MESSAGE("-- session load balanced proxy error handler: " + error.getSummary() + " for node: " + ptrConnection_->request().host() + 
                        " - trying next node for: " + ptrConnection_->request().uri());

   tryNextNode();

   maybeLogError(ptrConnection_->request(), error);
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
