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

#include <map>
#include <string>
#include <iostream>

#include <core/Error.hpp>

#include <monitor/events/EventDatabase.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>

#include <admin/utils/TableDataSource.hpp>

using namespace core;

namespace admin {
namespace pages {
namespace users {

namespace {

struct UserInfo
{
   UserInfo()
      : oldestSession(boost::date_time::not_a_date_time),
        lastSession(boost::date_time::not_a_date_time)
   {
   }

   std::string username;
   boost::posix_time::ptime oldestSession;
   boost::posix_time::ptime lastSession;
   boost::posix_time::time_duration usage;
};

struct UserQueryContext
{
   UserQueryContext()
      : unpairedSessionExitTime(boost::date_time::not_a_date_time)
   {
   }
   UserInfo userInfo;
   boost::posix_time::ptime unpairedSessionExitTime;
   PidType unpairedSessionPid;
};

typedef std::map<std::string,UserQueryContext> UserQueryContexts;

UserInfo userInfoFromContext(const UserQueryContexts::value_type& context)
{
   UserInfo userInfo = context.second.userInfo;
   userInfo.username = context.first;
   return userInfo;
}

bool usersQuery(const monitor::Event& event, UserQueryContexts* pUserContexts)
{
   using namespace boost::posix_time;

   // window of events we care about
   time_duration sevenDays = minutes(7 * 60 * 24);

   // get context (inserting if necessary)
   UserQueryContext& context = (*pUserContexts)[event.username()];

   // collect data based on session start
   if (event.id() == kSessionStartEvent)
   {
      // if this is more than 7 days old then abort the query
     if (event.timestamp() < (microsec_clock::universal_time() - sevenDays))
        return false;

      // check if this is the most recent session for the user
      if (context.userInfo.lastSession.is_not_a_date_time())
         context.userInfo.lastSession = event.timestamp();

      // always update the oldest session
      context.userInfo.oldestSession = event.timestamp();

      // was this the start of a session we previously noted the exit of?
      // if so then add the session's duration
      if (!context.unpairedSessionExitTime.is_not_a_date_time() &&
          (context.unpairedSessionPid == event.pid()))
      {
         // add to total
         time_duration sessionTime =
               context.unpairedSessionExitTime - event.timestamp();
         context.userInfo.usage += sessionTime;

         // reset waiting for next session exit
         context.unpairedSessionExitTime = boost::date_time::not_a_date_time;
         context.unpairedSessionPid = -1;
      }
      // session start with no exit, the session must still be running
      else if (context.unpairedSessionExitTime.is_not_a_date_time())
      {
         time_duration sessionTime =
               microsec_clock::universal_time() - event.timestamp();
         context.userInfo.usage += sessionTime;
      }
   }
   // record exits for later pairing with starts
   else if (event.id() == kSessionExitEvent)
   {
      context.unpairedSessionExitTime = event.timestamp();
      context.unpairedSessionPid = event.pid();
   }
   // offset idle time for suspends
   else if  (event.id() == kSessionSuspendEvent &&
             context.unpairedSessionPid == event.pid())
   {
      long suspendOffset = safe_convert::stringTo<long>(event.data(), 0);
      context.unpairedSessionExitTime -= minutes(suspendOffset);
   }


   return true;
}


void getServerUsers(std::vector<UserInfo>* pUsers)
{
   // get event db
   monitor::EventDatabase eventDB(admin::options().eventsPath());

   // run a query for user info
   UserQueryContexts contexts;
   eventDB.query(boost::bind(usersQuery, _1, &contexts));

   // create users from contexts
   std::transform(contexts.begin(),
                  contexts.end(),
                  std::back_inserter(*pUsers),
                  userInfoFromContext);
}

class UsersDataSource : public utils::TableDataSource<UserInfo>
{
public:
   explicit UsersDataSource(bool canLoginAsUser)
      : utils::TableDataSource<UserInfo>(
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
      if (canLoginAsUser_)
         entryJson["3"] = actionsHTML(row.username);
      return entryJson;
   }

   static std::vector<Column> columns(bool canLoginAsUser)
   {
      std::vector<Column> cols;
      cols.push_back(Column("Username", "", compareUsername, false));
      cols.push_back(Column("Last Session", "", compareLastSession));
      cols.push_back(Column("Usage (7-Day)", kColumnAlignCenter, compareUsage));
      if (canLoginAsUser)
         cols.push_back(Column("", kColumnAlignCenter));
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
   getServerUsers(&users);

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
