/*
 * UserPage.cpp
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

#include "UserPage.hpp"

#include <map>
#include <iostream>

#include <core/http/Request.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>

using namespace core;

namespace admin {
namespace pages {
namespace user {

namespace {

Error renderUser(const core::http::Request& request, std::ostream& ostr)
{
   // get the query string to determine the user
   std::string username = request.queryString();

   // break out the #
   std::string tab;
   size_t hashPos = username.find_first_of("#");
   if (hashPos != std::string::npos)
   {
      username = username.substr(0, hashPos);
      tab = username.substr(hashPos);
   }

   std::map<std::string,std::string> vars;
   vars["username"] = username;
   vars["tab"] = tab;
   return utils::renderTemplate("pages/user.html", vars, ostr);
}

} // anonymous namespace

Error initialize()
{

   admin::addPageHandler("users?", renderUser);

   return Success();
}

} // namespace user
} // namespace pages
} // namespace admin
