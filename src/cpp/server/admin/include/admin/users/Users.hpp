/*
 * Users.hpp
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

#include <string>
#include <vector>

#include <core/DateTime.hpp>

#ifndef SERVER_ADMIN_USERS_USERS_HPP
#define SERVER_ADMIN_USERS_USERS_HPP

namespace core {
   class Error;
}

namespace admin {
namespace users {

struct UserInfo
{
   UserInfo()
      : oldestSession(boost::date_time::not_a_date_time),
        lastSession(boost::date_time::not_a_date_time),
        averageMemoryBytes(0),
        averageCpuPercent(0)
   {
   }

   std::string username;
   boost::posix_time::ptime oldestSession;
   boost::posix_time::ptime lastSession;
   boost::posix_time::time_duration usage;
   double averageMemoryBytes;
   double averageCpuPercent;
};

void getServerUsers(int metricsDays, std::vector<UserInfo>* pUsers);

core::Error getUserAverageMemory(const std::string& username,
                                 int days,
                                 double* pAvgMemory);

core::Error getUserAverageCpuPercent(const std::string& username,
                                     int days,
                                     double* pAvgCpuPercent);

} // namesapce users
} // namespace admin

#endif // SERVER_ADMIN_USERS_USERS_HPP

