/*
 * NodeBroadcaster.cpp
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

#include "NodeBroadcaster.hpp"

#include <boost/foreach.hpp>
#include <boost/shared_ptr.hpp>

#include <shared_core/Error.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <server/load_balancer/Config.hpp>
#include "Common.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace load_balancer {

namespace {

void responseAccumulator(
  const rstudio::core::http::Response& response,
  boost::weak_ptr<rstudio::core::http::Socket> pDownstreamSocket)
{
   // During implementation there were cases where the nginx server rejected the request,
   // so we log the error here as well as a fall back.
   if (response.statusCode() >= 400)
   {
      LOG_ERROR_MESSAGE("Node broadcaster received response: " +
                        std::to_string(response.statusCode()) + ": " +
                        response.statusMessage());
   }
}

} // anonymous namespace

void broadcastRequest(boost::asio::io_context &ioContext,
                      const http::Request &request,
                      const http::ErrorHandler &errorHandler)
{
   std::vector<Node> nodes = config().onlineNodes(false);
   BOOST_FOREACH(const Node& node, nodes)
   {
      // don't broadcast requests to our own node
      if (node == config().localNode())
         continue;

      // if the node has been offline or unreachable for a while don't try to send
      if (!config().isValidNode(node.host, "broadcast server event"))
         continue;

      // clone the caller's request and adjust the host to refer to this node
      http::Request nodeRequest;
      nodeRequest.assign(request);
      nodeRequest.setHost(node.toString());

      sendRequest(ioContext,
                  node,
                  nodeRequest,
                  core::http::Headers(),
                  responseAccumulator,
                  errorHandler,
                  boost::shared_ptr<core::http::AsyncConnection>(),
                  session_proxy::ClientHandler(),
                  config().connectionTimeout());
   }
}


} // namespace load_balancer
} // namespace server
} // namespace rstudio
