/*
 * Sessions.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SERVER_ADMIN_SESSIONS_SESSIONS_HPP
#define SERVER_ADMIN_SESSIONS_SESSIONS_HPP

#include <vector>

#include <boost/function.hpp>

#include <core/DateTime.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/system/System.hpp>

#include <server_core/sessions/ActiveSessions.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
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
        memoryPercent(0),
        project(""),
        sessionId(""),
        workbench("")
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
   std::string project;
   std::string sessionId;
   std::string workbench;
};

void activeSessionInfoToAdminSessionInfo(const std::vector<server_core::sessions::SessionInfo>& sessions,
                                         std::vector<SessionInfo>* pSessions);

void activeLauncherSessionInfoToAdminSessionInfo(const std::vector<server_core::sessions::SessionInfo>& sessions,
                                                 std::vector<SessionInfo>* pSessions);

core::Error getActiveSessions(std::vector<SessionInfo>* pSessions);


} // namesapce sessions
} // namespace admin
} // namespace rstudio

#endif // SERVER_ADMIN_SESSIONS_SESSIONS_HPP

