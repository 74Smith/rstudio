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
        cpu(0),
        cpuPercent(0),
        memory(0),
        memoryPercent(0)
   {
   }

   bool emtpy() const { return username.empty(); }

   PidType pid;
   boost::posix_time::ptime startTime;
   std::string username;
   double cpu;
   double cpuPercent;
   double memory;
   double memoryPercent;
};



core::Error getActiveSessions(
   boost::function<void(const std::vector<SessionInfo>&)> onCompleted);


} // namesapce sessions
} // namespace admin

#endif // SERVER_ADMIN_SESSIONS_SESSIONS_HPP

