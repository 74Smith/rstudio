/*
 * Common.hpp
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

#ifndef SERVER_LOAD_BALANCER_COMMON_HPP
#define SERVER_LOAD_BALANCER_COMMON_HPP

#define kViaHeader             "Via"
#define kViaHeaderValue        "1.1 RStudio"
#define kRouteCookie           "session-host-route"

#include <string>

#include <boost/shared_ptr.hpp>

#include <core/http/Socket.hpp>
#include <core/http/Header.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/http/AsyncConnection.hpp>

#include <core/r_util/RSessionContext.hpp>

#include <server/session/ServerSessionProxy.hpp>

#include "Node.hpp"

namespace rstudio {
namespace core {
namespace http {
   class Header;
   class Request;
   class Response;
}
}
}

typedef boost::function<void(
  const rstudio::core::http::Response&,
  boost::weak_ptr<rstudio::core::http::Socket> pDownstreamSocket)> NodeResponseHandler;

namespace rstudio {
namespace server {
namespace load_balancer {

core::http::Header viaHeader(const core::http::Request& request);

Node connectionRoute(
            boost::shared_ptr<core::http::AsyncConnection> ptrConnection);

void sendRequest(boost::asio::io_service& ioService,
                 const Node& node,
                 const rstudio::core::http::Request& request,
                 const rstudio::core::http::Headers & extraHeaders,
                 const NodeResponseHandler& responseHandler,
                 const rstudio::core::http::ErrorHandler& errorHandler,
                 const boost::shared_ptr<core::http::AsyncConnection>& pClientConnection
                    = boost::shared_ptr<core::http::AsyncConnection>(),
                 const session_proxy::ClientHandler& clientHandler = session_proxy::ClientHandler(),
                 const boost::posix_time::time_duration& connectionTimeout
                    = boost::posix_time::time_duration(boost::posix_time::pos_infin));

void DIAGNOSTICS(const std::string& diagnostics,
                 const std::string& uri = std::string(),
                 const core::r_util::SessionContext& context = core::r_util::SessionContext());

} // namespace load_balancer
} // namespace server
} // namespace rstudio

#endif // SERVER_LOAD_BALANCER_COMMON_HPP

