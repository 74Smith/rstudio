/*
 * ServerPingdom.cpp
 * 
 * Created by J.J. Allaire.
 * 
 * Copyright 2009 RStudio Inc. All rights reserved.
 * 
 */

#include <core/Error.hpp>
#include <core/Log.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <server/ServerUriHandlers.hpp>

using namespace core;

namespace server {
namespace addins {
namespace pingdom {
      
namespace {

void handleRequest(const http::Request& request, http::Response* pResponse)
{
   pResponse->setNoCacheHeaders();
   
   pResponse->setContentType("text/xml");
   
   pResponse->setBody("<pingdom_http_custom_check>         "
                      "   <status>OK</status>              "
                      "   <response_time>1</response_time> "
                      "</pingdom_http_custom_check>        ");

}

} // anonymous namespace

Error initialize()
{
   uri_handlers::addBlocking("/pingdom", handleRequest);

   return Success();
}

} // namespace pingdom
} // namespace addins
} // namespace server

