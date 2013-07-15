/*
 * Users.cpp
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

#include <admin/users/Users.hpp>

#include <algorithm>
#include <boost/bind.hpp>

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/System.hpp>

#include <monitor/events/EventDatabase.hpp>

#include <admin/AdminOptions.hpp>

using namespace core;

namespace admin {
namespace users {

namespace {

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

   // get context (inserting if necessary)
   UserQueryContext& context = (*pUserContexts)[event.username()];

   // collect data based on session start
   if (event.id() == kSessionStartEvent)
   {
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
   }

   // detect only exits that occur in the last 30 days
   time_duration window = minutes(30 * 60 * 24);
   if ( event.timestamp() > (microsec_clock::universal_time() - window) )
   {
      // record exits for later pairing with starts
      if (event.id() == kSessionExitEvent)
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
   }

   return true;
}

} // anonymous namespace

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


} // namesapce users
} // namespace admin



