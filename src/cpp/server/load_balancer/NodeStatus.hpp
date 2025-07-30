/*
 * NodeStatus.hpp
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

#ifndef SERVER_LOAD_BALANCER_NODE_STATUS_HPP
#define SERVER_LOAD_BALANCER_NODE_STATUS_HPP

#include <vector>

#include <boost/function.hpp>
#include <boost/asio/io_context.hpp>

#include <core/http/AsyncConnection.hpp>

#include <server/load_balancer/Node.hpp>

#define kStatusPath     kLoadBalancerPath "/status"
#define kNodeStatusPath kLoadBalancerPath "/node-status"

namespace rstudio {
namespace core {
namespace http {
   class Request;
   class Response;
}
}
}

namespace rstudio {
namespace server {
namespace load_balancer {

typedef boost::function<void(std::vector<NodeStatus>)> NodeStatusHandler;

void nodeStatus(boost::asio::io_context& ioContext, NodeStatusHandler handler, bool excludeMissedCheckIn = false);

void handleNodeStatusRequest(const core::http::Request& request,
                             core::http::Response* pResponse);

void handleStatusRequest(
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection);


} // namespace load_balancer
} // namespace server
} // namespace rstudio

#endif // SERVER_LOAD_BALANCER_NODE_STATUS_HPP

