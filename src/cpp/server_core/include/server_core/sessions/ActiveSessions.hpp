/*
 * ActiveSessions.hpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
 *
 */

#ifndef SERVER_CORE_ACTIVE_SESSIONS_HPP
#define SERVER_CORE_ACTIVE_SESSIONS_HPP

#include <vector>

#include <core/http/AsyncConnection.hpp>
#include <shared_core/json/Json.hpp>
#include <core/system/System.hpp>

namespace rstudio {
namespace server_core {
namespace sessions {

struct SessionInfo
{
   SessionInfo()
      : pid(-1),
        startTime(boost::date_time::not_a_date_time)
   {
   }

   bool emtpy() const { return username.empty(); }

   PidType pid;
   boost::posix_time::ptime startTime;
   std::string username;
   std::string project;
   std::string sessionId;
   std::string workbench;
};

core::Error getActiveSessions(std::vector<SessionInfo>* pSessions);

core::Error getActiveLauncherSessions(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                                      boost::function<void(const std::vector<SessionInfo>&)> onCompleted,
                                      const std::string& rpcKey,
                                      bool includePending = false);

core::Error getLauncherSessionUtilization(const std::string& sessionId,
                                          const std::string& username,
                                          boost::shared_ptr<core::http::AsyncConnection> pConnection,
                                          boost::function<void(const core::json::Object&)> onUtilization,
                                          const std::string& rpcKey);

} // namespace sessions
} // namespace server_core
} // namespace rstudio

#endif // SERVER_CORE_ACTIVE_SESSIONS_HPP

