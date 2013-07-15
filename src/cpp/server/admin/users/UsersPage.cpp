/*
 * UsersPage.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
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

const int kMetricsDays = 30;

class UsersDataTable : public DataTable<UserInfo>
{
public:
   explicit UsersDataTable(bool canLoginAsUser)
      : DataTable<UserInfo>(
           "users",
           "Server Users",
           50,
           true, // show border
           true, // condensed
           columns(canLoginAsUser),
           SortSpec(0, false)),
           canLoginAsUser_(canLoginAsUser)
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
      entryJson["3"] = formatMB(row.averageMemoryBytes);
      entryJson["4"] = formatPercent(row.averageCpuPercent);
      if (canLoginAsUser_)
         entryJson["5"] = actionsHTML(row.username);
      return entryJson;
   }

   static std::vector<Column> columns(bool canLoginAsUser)
   {
      std::vector<Column> cols;
      cols.push_back(Column("Username", "", compareUsername, false));
      cols.push_back(Column("Last Session", "", compareLastSession));
      cols.push_back(Column(usageCaption(), kColAlignCenter, compareUsage));
      cols.push_back(Column("Avg Memory", kColAlignCenter, compareAvgMemory));
      cols.push_back(Column("Avg CPU %",
                            kColAlignCenter,
                            compareAvgCpuPercent));
      if (canLoginAsUser)
         cols.push_back(Column("", kColAlignCenter));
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
      return boost::str(fmt % kMetricsDays);
   }

private:
   bool canLoginAsUser_;
};

void usersDataSourceHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // check for privs
   using namespace admin::utils;
   bool canLogin = canLoginAsUser(pConnection->request());

   // get the users
   std::vector<users::UserInfo> users;
   users::getServerUsers(kMetricsDays, &users);

   // return the data
   UsersDataTable(canLogin).handleRequest(pConnection->request(),
                                           users,
                                           &pConnection->response());
   pConnection->writeResponse();
}



Error renderUsers(const core::http::Request& request, std::ostream& ostr)
{
   // check for privs
   bool canLogin = admin::utils::canLoginAsUser(request);

   std::map<std::string,std::string> vars;
   vars["datatable"] = UsersDataTable(canLogin).tableHTML();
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
