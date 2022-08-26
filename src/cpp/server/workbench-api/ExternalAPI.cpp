/*
 * ExternalAPI.cpp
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

#include "ExternalAPI.hpp"
#include "VersionEndpoint.hpp"
#include "ActiveSessionApi.hpp"

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <sstream>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/ServerScheduler.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace external_api {

Error initialize()
{  
   if (!server::options().serverOffline())
   {  
      uri_handlers::add(
               "/external/version",
               boost::bind(version::handleVersionRequest, _1));
      
      uri_handlers::add(
               "/external/v1/version",
               boost::bind(version::handleV1VersionRequest, _1));

      uri_handlers::add(
               "/external/session",
               boost::bind(active_session::handleActiveSessionRequest, _1));

      uri_handlers::add(
               "/external/v1/session",
               boost::bind(active_session::handleV1ActiveSessionRequest, _1));
   }

   return Success();
}

} // namespace external_api
} // namespace server
} // namespace rstudio
