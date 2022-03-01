/*
 * Sessions.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <admin/sessions/Sessions.hpp>

#include <boost/bind/bind.hpp>
#include <boost/regex.hpp>
#include <boost/foreach.hpp>
#include <boost/algorithm/string/split.hpp>

#include <core/DateTime.hpp>
#include <shared_core/Error.hpp>
#include <core/json/JsonRpc.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>
#include <core/r_util/RSessionContext.hpp>
#include <core/system/Environment.hpp>

#include <monitor/metrics/ProcessInfo.hpp>
#include <monitor/metrics/Utilization.hpp>

#include <server_core/sessions/SessionPidToContext.hpp>

#include <admin/AdminOptions.hpp>
#include <admin/AdminUtils.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace admin {
namespace sessions {

using namespace monitor::metrics;
using namespace core;

Error getActiveSessions(std::vector<SessionInfo>* pSessions)
{
   // get process info
   std::vector<server_core::sessions::SessionInfo> sessionInfos;
   Error error = server_core::sessions::getActiveSessions(&sessionInfos);
   if (error)
      return error;

   activeSessionInfoToAdminSessionInfo(sessionInfos, pSessions);

   return Success();
}

void activeSessionInfoToAdminSessionInfo(const std::vector<server_core::sessions::SessionInfo>& sessions,
                                         std::vector<SessionInfo>* pSessions)
{
   for (const server_core::sessions::SessionInfo& session : sessions)
   {
      SessionInfo sessionInfo;

      sessionInfo.pid = session.pid;
      sessionInfo.username = session.username;
      sessionInfo.project = session.project;
      sessionInfo.sessionId = session.sessionId;
      sessionInfo.startTime = session.startTime;
      sessionInfo.workbench = session.workbench;

      monitor::metrics::ProcessInfo proc(session.pid);

      CpuTimes cpuTimes;
      Error error = proc.cpuTimes(&cpuTimes);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }
      sessionInfo.cpu = cpuTimes.user + cpuTimes.system;

      error = proc.cpuPercent(boost::posix_time::milliseconds(50),
                              &sessionInfo.cpuPercent);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }

      MemoryInfo memInfo;
      error = proc.memoryInfo(&memInfo);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }
      sessionInfo.memory = memInfo.rss;

      error = proc.memoryPercent(&sessionInfo.memoryPercent);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }

      pSessions->push_back(sessionInfo);
   }
}

void activeLauncherSessionInfoToAdminSessionInfo(const std::vector<server_core::sessions::SessionInfo>& sessions,
                                                 std::vector<SessionInfo>* pSessions)
{
   for (const server_core::sessions::SessionInfo& session : sessions)
   {
      SessionInfo sessionInfo;

      sessionInfo.pid = session.pid;
      sessionInfo.username = session.username;
      sessionInfo.project = session.project;
      sessionInfo.sessionId = session.sessionId;
      sessionInfo.startTime = session.startTime;
      sessionInfo.workbench = session.workbench;

      pSessions->push_back(sessionInfo);
   }
}

} // namesapce sessions
} // namespace admin
} // namespace rstudio
