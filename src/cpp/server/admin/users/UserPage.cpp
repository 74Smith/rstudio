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
   return utils::renderTemplate("user.html", vars, ostr);
}

} // anonymous namespace

Error initializeUserPage()
{

   admin::addPageHandler("users?", renderUser);

   return Success();
}

} // namespace users
} // namespace admin
