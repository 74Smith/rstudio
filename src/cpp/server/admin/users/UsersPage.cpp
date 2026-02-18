/*
 * UsersPage.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <admin/users/UsersPage.hpp>

#include <map>
#include <string>
#include <iostream>

#include <shared_core/Error.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/text/TemplateFilter.hpp>

#include <server_core/sessions/SessionLocalStreams.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

#include <monitor/events/EventDatabase.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>
#include <admin/AdminDataTable.hpp>
#include <admin/Format.hpp>

#include <admin/users/Users.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace admin {
namespace users {

namespace {

class UsersDataTable : public DataTable<UserInfo>
{
public:
   UsersDataTable(bool showStatusColumn)
      : DataTable<UserInfo>(
           "users",
           "Users",
           50,
           true, // show border
           true, // condensed
           columns(showStatusColumn),
           SortSpec(showStatusColumn ? 1 : 0, false)),
           showStatusColumn_(showStatusColumn)
   {
   }

private:
   bool includeRow(const UserInfo& row, const std::string& term) const
   {
      return boost::algorithm::icontains(row.username, term);
   }

   json::Object rowAsJson(const UserInfo& row) const
   {
      using namespace admin::utils;
      json::Object entryJson;
      entryJson["0"] = formatUserLink(row.username);

      if (showStatusColumn_)
         entryJson["1"] = row.status;

      entryJson[showStatusColumn_ ? "2" : "1"] = formatDate(row.lastSession);
      entryJson[showStatusColumn_ ? "3" : "2"] = formatDuration(row.usage);
      bool haveMetrics = row.averageMemoryBytes > 0;
      if (haveMetrics)
      {
         entryJson[showStatusColumn_ ? "4" : "3"] = formatMB(row.averageMemoryBytes);
         entryJson[showStatusColumn_ ? "5" : "4"] = formatPercent(row.averageCpuPercent);
      }
      else
      {
         entryJson[showStatusColumn_ ? "4" : "3"] = "&mdash;";
         entryJson[showStatusColumn_ ? "5" : "4"] = "&mdash;";
      }
      return entryJson;
   }

   static std::vector<Column> columns(bool showStatusColumn)
   {
      std::vector<Column> cols;
      cols.push_back(Column("Username", "", compareUsername, false));

      if (showStatusColumn)
         cols.push_back(Column("Status", "", compareStatus, true));

      cols.push_back(Column("Last Session", "", compareLastSession));
      cols.push_back(Column(usageCaption(), kColAlignCenter, compareUsage));
      cols.push_back(Column("Avg Mem", kColAlignCenter, compareAvgMemory));
      cols.push_back(Column("Avg CPU %",
                            kColAlignCenter,
                            compareAvgCpuPercent));
      return cols;
   }

   static bool compareUsername(const UserInfo& a, const UserInfo& b)
   {
      return a.username < b.username;
   }

   static bool compareStatus(const UserInfo& a, const UserInfo& b)
   {
      return a.status < b.status;
   }

   static bool compareLastSession(const UserInfo& a, const UserInfo& b)
   {
      return a.lastSession < b.lastSession;
   }

   static bool compareUsage(const UserInfo& a, const UserInfo& b)
   {
      return a.usage < b.usage;
   }

   static bool compareAvgMemory(const UserInfo& a, const UserInfo& b)
   {
      return a.averageMemoryBytes < b.averageMemoryBytes;
   }

   static bool compareAvgCpuPercent(const UserInfo& a, const UserInfo& b)
   {
      return a.averageCpuPercent < b.averageCpuPercent;
   }

   static std::string usageCaption()
   {
      boost::format fmt("%1%-Day Use");
      return boost::str(fmt % admin::options().monitorMinuteArchiveDays());
   }

   bool showStatusColumn_;
};

Error getAllUsers(json::Array* pUsers)
{
   // get all of the users in the database for display in the admin
   json::Value result;
   FilePath socketPath(core::system::getenv(kServerRpcSocketPathEnvVar));
   Error error = socket_rpc::invokeRpc(socketPath,
                                       "/all-users",
                                       json::Object(),
                                       &result);
   if (error)
      return error;

   json::JsonRpcResponse response;
   if (response.parse(result, &response) &&
       response.result().isArray())
   {
      *pUsers = response.result().getValue<json::Array>();
      return Success();
   }
   else
   {
      LOG_ERROR_MESSAGE("licensed-users RPC returned invalid object: " + result.write());
      return Error(json::errc::ParseError, ERROR_LOCATION);
   }
}

void usersDataSourceHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // get users with reporting data
   std::vector<users::UserInfo> users;
   users::getServerUsers(&users);

   // get users from the database
   json::Array allUsers;
   Error error = getAllUsers(&allUsers);
   if (error)
   {
      pConnection->writeError(error);
      return;
   }

   for (const json::Value& val : allUsers)
   {
      if (val.isObject())
      {
         json::Object userObj = val.getObject();

         std::string username, status;
         error = json::readObject(userObj,
                                  "username", username,
                                  "status", status);
         if (error)
         {
            pConnection->writeError(error);
            LOG_ERROR(error);
            return;
         }

         bool userHasSession = false;
         for (UserInfo& info : users)
         {
            if (info.username == username)
            {
               info.status = status;
               userHasSession = true;
               break;
            }
         }

         if (!userHasSession)
         {
            // this user has no session data but we still want them to show up in the list
            // go ahead and add them with empty data
            UserInfo user;
            user.username = username;
            user.status = status;
            users.push_back(user);
         }
      }
   }

   // render table
   UsersDataTable(!allUsers.isEmpty()).handleRequest(pConnection->request(),
                                                          users,
                                                          &pConnection->response());
   pConnection->writeResponse();

}



Error renderUsers(const core::http::Request& request, std::ostream& ostr)
{
   json::Array allUsers;
   Error error = getAllUsers(&allUsers);
   if (error)
      return error;

   std::map<std::string,std::string> vars;
   vars["datatable"] = UsersDataTable(!allUsers.isEmpty()).tableHTML();
   FilePath usersTemplate = rstudio::admin::options().wwwPath().completeChildPath("templates/users.html");
   return core::text::renderTemplate(usersTemplate, vars, ostr);
}

} // anonymous namespace

Error initializeUsersPage()
{
   admin::addHandler("users-data-source", usersDataSourceHandler);
   admin::addHandler("license-usage", utils::licenseUsageHandler);

   admin::addPageHandler("users", renderUsers);

   return Success();
}

} // namespace users
} // namespace admin
} // namespace rstudio
