/*
 * AdminRouter.hpp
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

#ifndef SERVER_ADMIN_ROUTER_HPP
#define SERVER_ADMIN_ROUTER_HPP

#include <iosfwd>
#include <map>

#include <boost/utility.hpp>
#include <boost/function.hpp>

namespace core {
   class Error;
}

namespace admin {

class Router;
Router& router();

typedef boost::function<core::Error(std::ostream&)> PageHandler;

class Router
{
private:
   Router() {}
   friend Router& router();

public:

   void addPage(const std::string& page, PageHandler pageHandler);

private:
   std::map<std::string,PageHandler> pageHandlers_;
};



} // namespace admin

#endif // SERVER_ADMIN_ROUTER_HPP

