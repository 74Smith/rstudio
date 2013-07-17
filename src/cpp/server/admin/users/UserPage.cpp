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

Error renderDisplay(const std::string& name,
                    const std::map<std::string,std::string>& vars,
                    std::ostream& ostr)
{
   return utils::renderTemplate("user-" + name + ".html", vars, ostr);
}

Error renderStatsDisplay(std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   return renderDisplay("stats", vars, ostr);
}

Error renderSessionsDisplay(std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   return renderDisplay("sessions", vars, ostr);
}

Error renderLogsDisplay(std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   return renderDisplay("logs", vars, ostr);
}

Error renderUser(const core::http::Request& request, std::ostream& ostr)
{
   // determine the user
   std::string username = request.queryParamValue("id");
   if (username.empty())
      return pathNotFoundError(ERROR_LOCATION);

   // determine the display render function
   std::string display = request.queryParamValue("display");
   boost::function<Error(std::ostream&)> displayRenderFn;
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
   Error error = displayRenderFn(displayOstr);
   if (error)
      return error;

   std::map<std::string,std::string> vars;
   vars["username"] = username;
   vars["impersonate_button"] = "";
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
