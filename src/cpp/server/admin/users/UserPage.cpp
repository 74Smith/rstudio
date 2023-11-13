/*
 * UserPage.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <admin/users/UserPage.hpp>

#include <map>
#include <iostream>

#include <boost/format.hpp>

#include <core/http/Request.hpp>
#include <core/text/TemplateFilter.hpp>

#include <server_core/sessions/SessionLocalStreams.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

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

Error renderStatsView(const std::string& username, const std::string& logFileName, std::ostream& ostr)
{
   // render template
   using namespace admin::utils;
   std::map<std::string,std::string> vars;
   vars["charts"] = importChartsHTML();
   vars["username"] = string_utils::jsLiteralEscape(username);
   return renderView("stats", vars, ostr);
}

Error renderLogsView(const std::string& username, const std::string& logFileName, std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   vars["username"] = username;
   vars["datatable"] = admin::logs::LogsDataTable(username, false, logFileName).tableHTML();
   logs::initLogFileVars(vars, logFileName);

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

std::string createLockButton(const std::string& username)
{
   // determine status of the user
   json::Value result;
   FilePath socketPath(core::system::getenv(kServerRpcSocketPathEnvVar));
   Error error = socket_rpc::invokeRpc(socketPath,
                                       "/licensed-users",
                                       json::Object(),
                                       &result);
   if (!error)
   {
      json::JsonRpcResponse response;
      if (response.parse(result, &response) &&
          response.result().isArray())
      {
         const json::Array& licensedUsers = response.result().getArray();
         if (licensedUsers.isEmpty())
            return std::string();

         for (const json::Value& val : licensedUsers)
         {
            if (val.isObject())
            {
               json::Object userObj = val.getObject();

               std::string user, status;
               error = json::readObject(userObj,
                                        "username", user,
                                        "status", status);
               if (error)
               {
                  LOG_ERROR(error);
                  return std::string();
               }

               if (user != username)
                  continue;

               if (status == "Locked")
               {
                  // create an unlock button
                  boost::format fmt(
                     "<a class='btn' title='Unlock user'"
                     "   onclick=\"doUnlockUser('%1%'); return false;\">"
                     "     <i class='icon-lock admin-button-icon'></i>"
                     "</a>");

                  return boost::str(fmt % username);
               }
               else
               {
                  // create a lock button
                  boost::format fmt(
                     "<a class='btn' title='Lock user'"
                     "   onclick=\"doLockUser('%1%'); return false;\">"
                     "     <i class='icon-unlock admin-button-icon'></i>"
                     "</a>");

                  return boost::str(fmt % username);
               }
            }
         }
      }
      else
      {
         LOG_ERROR_MESSAGE("licensed-users RPC returned invalid object: " + result.write());
      }
   }
   else
   {
      LOG_ERROR(error);
   }

   return std::string();
}

Error getUsernameFromRequest(const core::http::Request& request,
                             std::string* pUsername)
{
   json::Value bodyVal;
   Error error = bodyVal.parse(request.body());
   if (error)
      return error;

   if (!bodyVal.isObject())
   {
      error = Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);
      return error;
   }

   json::Object requestObj = bodyVal.getObject();
   return json::readObject(requestObj, "username", *pUsername);
}

Error renderUser(const core::http::Request& request, std::ostream& ostr)
{
   // determine the user
   std::string username = request.queryParamValue(logs::kUserQueryParam);
   if (username.empty())
      return pathNotFoundError(ERROR_LOCATION);

   std::string logFileName = request.queryParamValue(logs::kLogFileNameQueryParam);

   // build the impersonate button (if we have the right privs)
   std::string impersonateButton;
   if (admin::utils::canLoginAsUser(request))
      impersonateButton = createImpersonateButton(username);

   // determine the view render function
   std::string view = request.queryParamValue("view");
   boost::function<Error(const std::string&, const std::string&, std::ostream&)> viewRenderFn;
   if (view == "stats")
      viewRenderFn = renderStatsView;
   else if (view == "logs")
      viewRenderFn = renderLogsView;
   if (!viewRenderFn)
      return pathNotFoundError(ERROR_LOCATION);

   // render the view
   std::ostringstream viewOstr;
   Error error = viewRenderFn(username, logFileName, viewOstr);
   if (error)
      return error;

   std::map<std::string,std::string> vars;
   vars["username"] = username;
   vars["username_encoded"] = core::http::util::urlEncode(username);
   vars["impersonate_button"] = impersonateButton;
   vars["lock_button"] = createLockButton(username);
   vars["view"] = viewOstr.str();
   FilePath userTemplate = rstudio::admin::options().wwwPath().completeChildPath("templates/user.html");
   return core::text::renderTemplate(userTemplate, vars, ostr);
}

void lockUser(const http::Request& request,
              http::Response* pResponse)
{
   json::Array params;
   json::Object param;

   std::string username;
   Error error = getUsernameFromRequest(request, &username);
   if (error)
   {
      LOG_ERROR(error);
      pResponse->setError(error);
      return;
   }

   params.push_back(json::Value(username));
   params.push_back(false); // do not allow use of --force flag
   param["method"] = "lock-user";
   param["params"] = params;

   json::Value result;
   FilePath socketPath(core::system::getenv(kServerRpcSocketPathEnvVar));
   error = socket_rpc::invokeRpc(socketPath,
                                 "/lock-user",
                                 param,
                                 &result);
   if (!error)
   {
      json::JsonRpcResponse response;
      if (response.parse(result, &response))
         json::setJsonRpcResponse(response, pResponse);
   }
   else
   {
      LOG_ERROR(error);
      pResponse->setError(error);
   }
}

void unlockUser(const http::Request& request,
                http::Response* pResponse)
{
   json::Array params;
   json::Object param;

   std::string username;
   Error error = getUsernameFromRequest(request, &username);
   if (error)
   {
      LOG_ERROR(error);
      pResponse->setError(error);
      return;
   }

   params.push_back(json::Value(username));
   params.push_back(false); // do not allow use --force flag
   param["method"] = "unlock-user";
   param["params"] = params;

   json::Value result;
   FilePath socketPath(core::system::getenv(kServerRpcSocketPathEnvVar));
   error = socket_rpc::invokeRpc(socketPath,
                                 "/unlock-user",
                                 param,
                                 &result);
   if (!error)
   {
      json::JsonRpcResponse response;
      if (response.parse(result, &response))
         json::setJsonRpcResponse(response, pResponse);
   }
   else
   {
      LOG_ERROR(error);
      pResponse->setError(error);
   }
}

} // anonymous namespace

Error initializeUserPage()
{
   admin::addPageHandler("users?user=", renderUser);
   admin::addBlockingHandler("lock-user", lockUser);
   admin::addBlockingHandler("unlock-user", unlockUser);

   return Success();
}

} // namespace users
} // namespace admin
} // namespace rstudio
