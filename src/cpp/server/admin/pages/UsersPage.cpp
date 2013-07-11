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

#include "UsersPage.hpp"

#include <iostream>

#include <core/Error.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>

#include <admin/utils/TableDataSource.hpp>

using namespace core;

namespace admin {
namespace pages {
namespace users {

namespace {

struct UserInfo
{
   std::string username;
};

Error getServerUsers(std::vector<UserInfo>* pUsers)
{
   UserInfo user1;
   user1.username = "jjallaire";
   pUsers->push_back(user1);

   UserInfo user2;
   user2.username = "testuser";
   pUsers->push_back(user2);

   return Success();
}

class UsersDataSource : public utils::TableDataSource<UserInfo>
{
public:
   explicit UsersDataSource(bool canLoginAsUser)
      : utils::TableDataSource<UserInfo>(
           "users",
           "Server Users",
           "(No users)",
           50,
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
      entryJson["0"] = formatString(row.username);
      if (canLoginAsUser_)
         entryJson["1"] = actionsHTML(row.username);
      return entryJson;
   }

   static std::vector<Column> columns(bool canLoginAsUser)
   {
      std::vector<Column> cols;
      cols.push_back(Column("Username", "", compareUsername, false));
      if (canLoginAsUser)
         cols.push_back(Column("", kColumnAlignCenter));
      return cols;
   }

   static bool compareUsername(const UserInfo& a, const UserInfo& b)
   {
      return a.username < b.username;
   }

   std::string actionsHTML(const std::string& username) const
   {
      boost::format fmt(
         "<a class='btn btn-mini' title='Login as user and join session'"
         "   onclick=\"doSessionImpersonate('%1%', null); return false;\">"
         "     <i class='icon-signin admin-button-icon'></i>"
         "</a>");

      return boost::str(fmt % username);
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
   std::vector<UserInfo> users;
   Error error = getServerUsers(&users);
   if (error)
      pConnection->writeError(error);

   // return the data
   UsersDataSource(canLogin).handleRequest(pConnection->request(),
                                           users,
                                           &pConnection->response());
   pConnection->writeResponse();
}



Error renderUsers(const core::http::Request& request, std::ostream& ostr)
{
   // check for privs
   bool canLogin = admin::utils::canLoginAsUser(request);

   std::map<std::string,std::string> vars;
   vars["datatable"] = UsersDataSource(canLogin).tableHTML();
   return utils::renderTemplate("pages/users.html", vars, ostr);
}

} // anonymous namespace

Error initialize()
{
   admin::addHandler("users-data-source", usersDataSourceHandler);

   admin::addPageHandler("users", renderUsers);

   return Success();
}

} // namespace users
} // namespace pages
} // namespace admin
