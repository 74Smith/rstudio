/*
 * UserPage.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <admin/users/UserPage.hpp>

#include <map>
#include <iostream>

#include <core/http/Request.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>

using namespace core;

namespace admin {
namespace users {

namespace {

Error renderUser(const core::http::Request& request, std::ostream& ostr)
{
   // determine the user
   std::string username = request.queryParamValue("id");
   if (username.empty())
      return pathNotFoundError(ERROR_LOCATION);

   std::map<std::string,std::string> vars;
   vars["username"] = username;
   vars["impersonate_button"] = "";
   return utils::renderTemplate("user.html", vars, ostr);
}

} // anonymous namespace

Error initializeUserPage()
{

   admin::addPageHandler("users?id=", renderUser);

   return Success();
}

} // namespace users
} // namespace admin
