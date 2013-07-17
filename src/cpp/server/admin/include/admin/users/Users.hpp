/*
 * Users.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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
      : lastSession(boost::date_time::not_a_date_time),
        averageMemoryBytes(0),
        averageCpuPercent(0)
   {
   }

   bool empty() const { return username.empty(); }

   bool noSessions() const { return lastSession.is_not_a_date_time(); }

   std::string username;
   boost::posix_time::ptime lastSession;
   boost::posix_time::time_duration usage;
   double averageMemoryBytes;
   double averageCpuPercent;
};

void getServerUsers(std::vector<UserInfo>* pUsers);

core::Error getUserAverageMemory(const std::string& username,
                                 double* pAvgMemory);

core::Error getUserAverageCpuPercent(const std::string& username,
                                     double* pAvgCpuPercent);

core::Error initialize();

} // namesapce users
} // namespace admin

#endif // SERVER_ADMIN_USERS_USERS_HPP

