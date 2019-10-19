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
#include <core/text/TemplateFilter.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>

#include <admin/users/Users.hpp>
#include <admin/logs/Logs.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace admin {
namespace users {

namespace {

Error renderView(const std::string& name,
                    const std::map<std::string,std::string>& vars,
                    std::ostream& ostr)
{
   std::string userFileName = "user-" + name +".html";
   FilePath userTemplate = rstudio::admin::options().wwwPath().completeChildPath("templates/" + userFileName);
   return core::text::renderTemplate(userTemplate, vars, ostr);
}

Error renderStatsView(const std::string& username, std::ostream& ostr)
{
   // render template
   using namespace admin::utils;
   std::map<std::string,std::string> vars;
   vars["charts"] = importChartsHTML();
   vars["username"] = string_utils::jsLiteralEscape(username);
   return renderView("stats", vars, ostr);
}

Error renderLogsView(const std::string& username, std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   vars["datatable"] = admin::logs::LogsDataTable(username, false).tableHTML();
   return renderView("logs", vars, ostr);
}

std::string createImpersonateButton(const std::string& username)
{
   boost::format fmt(
      "<a class='btn' title='Login as user'"
      "   onclick=\"doSessionImpersonate('%1%', '', null); return false;\">"
      "     <i class='icon-signin admin-button-icon'></i>"
      "</a>");

   return boost::str(fmt % username);
}

Error renderUser(const core::http::Request& request, std::ostream& ostr)
{
   // determine the user
   std::string username = request.queryParamValue("user");
   if (username.empty())
      return pathNotFoundError(ERROR_LOCATION);

   // build the impersonate button (if we have the right privs)
   std::string impersonateButton;
   if (admin::utils::canLoginAsUser(request))
      impersonateButton = createImpersonateButton(username);

   // determine the view render function
   std::string view = request.queryParamValue("view");
   boost::function<Error(const std::string&, std::ostream&)> viewRenderFn;
   if (view == "stats")
      viewRenderFn = renderStatsView;
   else if (view == "logs")
      viewRenderFn = renderLogsView;
   if (!viewRenderFn)
      return pathNotFoundError(ERROR_LOCATION);

   // render the view
   std::ostringstream viewOstr;
   Error error = viewRenderFn(username, viewOstr);
   if (error)
      return error;

   std::map<std::string,std::string> vars;
   vars["username"] = username;
   vars["username_encoded"] = core::http::util::urlEncode(username);
   vars["impersonate_button"] = impersonateButton;
   vars["view"] = viewOstr.str();
   FilePath userTemplate = rstudio::admin::options().wwwPath().completeChildPath("templates/user.html");
   return core::text::renderTemplate(userTemplate, vars, ostr);
}

} // anonymous namespace

Error initializeUserPage()
{

   admin::addPageHandler("users?user=", renderUser);

   return Success();
}

} // namespace users
} // namespace admin
} // namespace rstudio
