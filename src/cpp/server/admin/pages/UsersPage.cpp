/*
 * UsersPage.cpp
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

#include "UsersPage.hpp"

#include <iostream>

#include <core/Error.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>

using namespace core;

namespace admin {
namespace pages {
namespace users {

namespace {

Error renderUsers(const core::http::Request& request, std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   return utils::renderTemplate("pages/users.html", vars, ostr);
}

} // anonymous namespace

Error initialize()
{
   admin::addPageHandler("users", renderUsers);

   return Success();
}

} // namespace users
} // namespace pages
} // namespace admin
