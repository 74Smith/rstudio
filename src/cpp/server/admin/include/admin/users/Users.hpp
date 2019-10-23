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

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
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
   std::string status;
   boost::posix_time::ptime lastSession;
   boost::posix_time::time_duration usage;
   double averageMemoryBytes;
   double averageCpuPercent;
};


struct UserEvent
{
   enum Type
   {
      kLogin = 0,
      kLogout = 1,
      kSession = 2
   };

   UserEvent(
         Type type,
         boost::posix_time::ptime startTime,
         boost::posix_time::ptime endTime = boost::date_time::not_a_date_time)
      : type(type), startTime(startTime), endTime(endTime)
   {
   }

   Type type;
   boost::posix_time::ptime startTime;
   boost::posix_time::ptime endTime;
};

struct UserData
{
   UserInfo info;
   std::vector<UserEvent> events;
};


void getUserData(const std::string& username, UserData* pData);

void getServerUsers(std::vector<UserInfo>* pUsers);

core::Error getUserAverageMemory(const std::string& username,
                                 double* pAvgMemory);

core::Error getUserAverageCpuPercent(const std::string& username,
                                     double* pAvgCpuPercent);

core::Error initialize();

} // namesapce users
} // namespace admin
} // namespace rstudio

#endif // SERVER_ADMIN_USERS_USERS_HPP

