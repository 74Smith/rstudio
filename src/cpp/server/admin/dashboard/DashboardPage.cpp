/*
 * DashboardPage.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <admin/dashboard/DashboardPage.hpp>

#include <iostream>

#include <core/Error.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>

using namespace core;

namespace admin {
namespace dashboard {

namespace {

Error renderDashboard(const core::http::Request& request, std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   vars["charts"] = utils::importChartsHTML();
   return utils::renderTemplate("dashboard.html", vars, ostr);
}

} // anonymous namespace

Error initializeDashboardPage()
{
   admin::addPageHandler("dashboard", renderDashboard);

   return Success();
}

} // namespace dashboard
} // namespace admin
