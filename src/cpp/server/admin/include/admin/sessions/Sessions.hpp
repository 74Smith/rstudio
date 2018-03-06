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
        sessionId("")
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
};


core::Error getActiveSessions(
   boost::function<void(const std::vector<SessionInfo>&)> onCompleted);

core::Error getActiveSpawnerSessions(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   boost::function<void(const std::vector<SessionInfo>&)> onCompleted,
   const std::string& rpcKey);


} // namesapce sessions
} // namespace admin
} // namespace rstudio

#endif // SERVER_ADMIN_SESSIONS_SESSIONS_HPP

