/*
 * ServerHealthCheck.cpp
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

#include "ServerHealthCheck.hpp"

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <server/ServerOptions.hpp>
#include <server/ServerUriHandlers.hpp>

using namespace core;

namespace server {
namespace health_check {

namespace {

void handleRequest(const http::Request& request, http::Response* pResponse)
{
   pResponse->setNoCacheHeaders();
   pResponse->setContentType("text/plain");
   pResponse->setBody("RStudio Server Running");
}

} // anonymous namespace

Error initialize()
{
   // add the health check if we aren't offline
   if (!server::options().serverOffline())
      uri_handlers::addBlocking("/health_check", handleRequest);

   return Success();
}
   
} // namespace health_check
} // namespace server

