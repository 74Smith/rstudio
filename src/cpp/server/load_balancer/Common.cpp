/*
 * Common.cpp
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

#include "Common.hpp"

#include <core/Log.hpp>
#include <core/Error.hpp>

#include <core/http/Header.hpp>
#include <core/http/Request.hpp>

#include <server/auth/ServerSecureCookie.hpp>

using namespace core;

namespace server {
namespace load_balancer {

http::Header viaHeader(const http::Request& request)
{
   std::string via = request.headerValue(kViaHeader);
   if (!via.empty())
      via += ", " kViaHeaderValue;
   else
      via = kViaHeaderValue;
   return http::Header(kViaHeader, via);
}

bool parseNode(const std::string& node,
               std::string* pAddress,
               std::string* pPort)
{
   std::size_t colonPos = node.find(':');
   if (colonPos == std::string::npos)
   {
      LOG_ERROR_MESSAGE("Invalid node value: "+ node);
      return false;
   }
   *pAddress = node.substr(0, colonPos);
   *pPort = node.substr(colonPos + 1);
   return true;
}

std::string connectionRoute(
         boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   using namespace auth;
   const http::Request& request = ptrConnection->request();
   return secure_cookie::readSecureCookie(request, kRouteCookie);
}


} // namespace load_balancer
} // namespace server
