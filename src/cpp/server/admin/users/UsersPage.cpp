/*
 * UsersPage.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include <admin/users/Users.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace admin {
namespace users {

namespace {

class UsersDataTable : public DataTable<UserInfo>
{
public:
   UsersDataTable()
      : DataTable<UserInfo>(
           "users",
           "Users",
           50,
           true, // show border
           true, // condensed
           columns(),
           SortSpec(0, false))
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
      entryJson["1"] = row.status;
      entryJson["2"] = formatDate(row.lastSession);
      entryJson["3"] = formatDuration(row.usage);
      bool haveMetrics = row.averageMemoryBytes > 0;
      if (haveMetrics)
      {
         entryJson["4"] = formatMB(row.averageMemoryBytes);
         entryJson["5"] = formatPercent(row.averageCpuPercent);
      }
      else
      {
         entryJson["4"] = "&mdash;";
         entryJson["5"] = "&mdash;";
      }
      return entryJson;
   }

   static std::vector<Column> columns()
   {
      std::vector<Column> cols;
      cols.push_back(Column("Username", "", compareUsername, false));
      cols.push_back(Column("Status", "", compareStatus, false));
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
};

void usersDataSourceHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // get the users
   std::vector<users::UserInfo> users;
   users::getServerUsers(&users);

   // get their current license statuses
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
         for (const json::Value& val : licensedUsers)
         {
            if (val.isObject())
            {
               json::Object userObj = val.getObject();

               std::string username, status;
               error = json::readObject(userObj,
                                        "username", &username,
                                        "status", &status);
               if (error)
               {
                  pConnection->writeError(error);
                  LOG_ERROR(error);
                  return;
               }

               for (UserInfo& info : users)
               {
                  if (info.username == username)
                  {
                     info.status = status;
                     break;
                  }
               }
            }
         }

         UsersDataTable().handleRequest(pConnection->request(),
                                        users,
                                        &pConnection->response());
         pConnection->writeResponse();
      }
      else
      {
         pConnection->writeError(Error(json::errc::ParseError, ERROR_LOCATION));
         LOG_ERROR_MESSAGE("licensed-users RPC returned invalid object: " + result.write());
      }
   }
   else
   {
      pConnection->writeError(error);
      LOG_ERROR(error);
   }
}



Error renderUsers(const core::http::Request& request, std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   vars["datatable"] = UsersDataTable().tableHTML();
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
