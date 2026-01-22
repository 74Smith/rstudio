/*
 * ServerWorkspaces.hpp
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

#ifndef SERVER_WORKSPACES_WORKSPACES_HPP
#define SERVER_WORKSPACES_WORKSPACES_HPP

#include <boost/asio/io_context.hpp>
#include <shared_core/json/Json.hpp>
#include <core/http/AsyncClient.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace workspaces {
  
core::Error initialize();

void sendMethodToWorkspaces(
   boost::asio::io_context& ioContext,
   const std::string& username,
   const std::string& method,
   const core::json::Value& params,
   core::http::ResponseHandler responseHandler,
   core::http::ErrorHandler errorHandler,
   core::http::ChunkHandler chunkHandler = core::http::ChunkHandler(),
   core::http::ConnectionRetryProfile retryProfile = core::http::ConnectionRetryProfile());

int getUserLimitStatus();

} // namespace workspaces
} // namespace server
} // namespace rstudio

#endif // SERVER_WORKSPACES_WORKSPACES_HPP

