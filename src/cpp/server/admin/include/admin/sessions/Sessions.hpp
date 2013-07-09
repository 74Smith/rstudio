/*
 * Sessions.hpp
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

#ifndef SERVER_ADMIN_SESSIONS_SESSIONS_HPP
#define SERVER_ADMIN_SESSIONS_SESSIONS_HPP

#include <vector>

#include <boost/function.hpp>

#include <core/DateTime.hpp>
#include <core/system/System.hpp>

namespace core {
   class Error;
}

namespace admin {
namespace sessions {

struct SessionInfo
{
   SessionInfo()
      : pid(-1),
        startTime(boost::date_time::not_a_date_time),
        cpuPercent(0),
        rssMemory(0),
        vmsMemory(0)
   {
   }

   bool emtpy() const { return username.empty(); }

   PidType pid;
   std::string username;
   boost::posix_time::ptime startTime;
   double cpuPercent;
   long rssMemory;
   long vmsMemory;
};



core::Error getActiveSessions(
   boost::function<void(const std::vector<SessionInfo>&)> onCompleted);


} // namesapce sessions
} // namespace admin

#endif // SERVER_ADMIN_SESSIONS_SESSIONS_HPP

