/*
 * HomePage.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <admin/home/HomePage.hpp>

#include <iostream>

#include <core/Error.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>

using namespace core;

namespace admin {
namespace home {

namespace {

Error renderHome(const core::http::Request& request, std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   return utils::renderTemplate("home.html", vars, ostr);
}

} // anonymous namespace

Error initializeHomePage()
{
   admin::addPageHandler("home", renderHome);

   return Success();
}

} // namespace home
} // namespace admin
