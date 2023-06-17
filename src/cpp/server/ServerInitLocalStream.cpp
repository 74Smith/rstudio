/*
 * ServerInitLocalStream.cpp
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

#include <shared_core/Error.hpp>

#include <core/http/LocalStreamAsyncServer.hpp>

#include <server/ServerConstants.hpp>
#include <server/ServerOptions.hpp>
#include <server/ServerPaths.hpp>

#include "ServerMetrics.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {

http::AsyncServer* httpServerCreate(const http::Headers& additionalHeaders)
{
   return new http::LocalStreamAsyncServer("RStudio",
                                           std::string(),
                                           rstudio::core::FileMode::ALL_READ_WRITE,
                                           !options().wwwEnableOriginCheck(),
                                           options().wwwAllowedOrigins(),
                                           additionalHeaders,
                                           options().statsMonitorSeconds(),
                                           metrics::statsProvider());
}

Error httpServerInit(http::AsyncServer* pAsyncServer)
{
   return dynamic_cast<http::LocalStreamAsyncServer*>(pAsyncServer)->init(serverLocalSocketPath());
}

} // namespace server
} // namespace rstudio
