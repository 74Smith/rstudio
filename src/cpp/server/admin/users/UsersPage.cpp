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

#include <core/Error.hpp>

#include <monitor/events/EventDatabase.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>
#include <admin/AdminDataTable.hpp>

#include <admin/users/Users.hpp>

using namespace core;

namespace admin {
namespace users {

namespace {

class UsersDataTable : public DataTable<UserInfo>
{
public:
   UsersDataTable()
      : DataTable<UserInfo>(
           "users",
           "Server Users",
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
      json::Object entryJson;
      entryJson["0"] = formatUserLink(row.username);
      entryJson["1"] = formatDate(row.lastSession);
      entryJson["2"] = formatDuration(row.usage);
      bool haveMetrics = row.averageMemoryBytes > 0;
      if (haveMetrics)
      {
         entryJson["3"] = formatMB(row.averageMemoryBytes);
         entryJson["4"] = formatPercent(row.averageCpuPercent);
      }
      else
      {
         entryJson["3"] = "&mdash;";
         entryJson["4"] = "&mdash;";
      }
      return entryJson;
   }

   static std::vector<Column> columns()
   {
      std::vector<Column> cols;
      cols.push_back(Column("Username", "", compareUsername, false));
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

   static std::string actionsHTML(const std::string& username)
   {
      boost::format fmt(
         "<a class='btn btn-mini' title='Login as user and join session'"
         "   onclick=\"doSessionImpersonate('%1%', null); return false;\">"
         "     <i class='icon-signin admin-button-icon'></i>"
         "</a>");

      return boost::str(fmt % username);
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

   // return the data
   UsersDataTable().handleRequest(pConnection->request(),
                                  users,
                                  &pConnection->response());
   pConnection->writeResponse();
}



Error renderUsers(const core::http::Request& request, std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   vars["datatable"] = UsersDataTable().tableHTML();
   return utils::renderTemplate("users.html", vars, ostr);
}

} // anonymous namespace

Error initializeUsersPage()
{
   admin::addHandler("users-data-source", usersDataSourceHandler);

   admin::addPageHandler("users", renderUsers);

   return Success();
}

} // namespace users
} // namespace admin
