/*
 * UserPage.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <admin/users/UserPage.hpp>

#include <map>
#include <iostream>

#include <boost/format.hpp>

#include <core/http/Request.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>

#include <admin/users/Users.hpp>
#include <admin/logs/Logs.hpp>

using namespace core;

namespace admin {
namespace users {

namespace {

Error renderDisplay(const std::string& name,
                    const std::map<std::string,std::string>& vars,
                    std::ostream& ostr)
{
   return utils::renderTemplate("user-" + name + ".html", vars, ostr);
}

Error renderStatsDisplay(const std::string& username,
                         std::ostream& ostr)
{
   // get user data
   UserData userData;
   getUserData(username, &userData);

   // render template
   using namespace admin::utils;
   std::map<std::string,std::string> vars;
   vars["last_session"] = formatDate(userData.info.lastSession);
   vars["usage"] = formatDuration(userData.info.usage);
   vars["avg_memory"] = formatMB(userData.info.averageMemoryBytes);
   vars["avg_cpu_percent"] = formatPercent(userData.info.averageCpuPercent);
   return renderDisplay("stats", vars, ostr);
}

Error renderSessionsDisplay(const std::string& username,
                            std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   return renderDisplay("sessions", vars, ostr);
}

Error renderLogsDisplay(const std::string& username,
                        std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   vars["datatable"] = admin::logs::LogsDataTable(username, false).tableHTML();
   return renderDisplay("logs", vars, ostr);
}

std::string createImpersonateButton(const std::string& username)
{
   boost::format fmt(
      "<a class='btn' title='Login as user'"
      "   onclick=\"doSessionImpersonate('%1%', null); return false;\">"
      "     <i class='icon-signin admin-button-icon'></i>"
      "</a>");

   return boost::str(fmt % username);
}

Error renderUser(const core::http::Request& request, std::ostream& ostr)
{
   // determine the user
   std::string username = request.queryParamValue("id");
   if (username.empty())
      return pathNotFoundError(ERROR_LOCATION);

   // build the impersonate button (if we have the right privs)
   std::string impersonateButton;
   if (admin::utils::canLoginAsUser(request))
      impersonateButton = createImpersonateButton(username);

   // determine the display render function
   std::string display = request.queryParamValue("display");
   boost::function<Error(const std::string&, std::ostream&)> displayRenderFn;
   if (display == "stats")
      displayRenderFn = renderStatsDisplay;
   else if (display == "sessions")
      displayRenderFn = renderSessionsDisplay;
   else if (display == "logs")
      displayRenderFn = renderLogsDisplay;
   if (!displayRenderFn)
      return pathNotFoundError(ERROR_LOCATION);

   // render the display
   std::ostringstream displayOstr;
   Error error = displayRenderFn(username, displayOstr);
   if (error)
      return error;

   std::map<std::string,std::string> vars;
   vars["username"] = username;
   vars["impersonate_button"] = impersonateButton;
   vars["display"] = displayOstr.str();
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
