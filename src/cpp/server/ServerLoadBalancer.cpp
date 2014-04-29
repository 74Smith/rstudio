/*
 * ServerLoadBalancer.cpp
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

#include "ServerLoadBalancer.hpp"

#include <core/Error.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <server/ServerUriHandlers.hpp>

using namespace core;

namespace server {
namespace load_balancer {
  
namespace {

void handleNodeStatusRequest(const http::Request& request,
                         http::Response* pResponse)
{

   pResponse->setStatusCode(http::status::Ok);
   pResponse->setBodyUnencoded("Here is the status");
}


} // anonymous namespace


std::string ipRules()
{
   return std::string();
}

Error initialize()
{

   server::uri_handlers::addBlocking("/load-balancer/node-status",
                                     handleNodeStatusRequest);


   return Success();
}



} // namespace load_balancer
} // namespace server

