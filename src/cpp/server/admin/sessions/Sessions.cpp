/*
 * Sessions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <admin/sessions/Sessions.hpp>

#include <boost/bind.hpp>
#include <boost/regex.hpp>
#include <boost/foreach.hpp>
#include <boost/algorithm/string/split.hpp>

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>
#include <core/r_util/RSessionContext.hpp>
#include <core/system/Environment.hpp>

#include <monitor/metrics/ProcessInfo.hpp>
#include <monitor/metrics/Utilization.hpp>

#include <admin/AdminOptions.hpp>
#include <admin/AdminUtils.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace admin {
namespace sessions {

using namespace monitor::metrics;

Error getActiveSessions(boost::function<void(const std::vector<SessionInfo>&)> onCompleted)
{
   // get process info
   std::vector<ProcessInfo> processes = monitor::metrics::getActiveSessions();
   std::vector<SessionInfo> sessions;
   BOOST_FOREACH(const ProcessInfo& proc, processes)
   {
      SessionInfo sessionInfo;
      sessionInfo.pid = proc.pid();

      Error error = proc.creationTime(&sessionInfo.startTime);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }

      error = proc.username(&sessionInfo.username);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }

      CpuTimes cpuTimes;
      error = proc.cpuTimes(&cpuTimes);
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

      std::vector<std::string> arguments = proc.arguments();
      getProcessArgument(arguments, "-p", &sessionInfo.project);
      getProcessArgument(arguments, "-s", &sessionInfo.sessionId);

      sessions.push_back(sessionInfo);
   }

   onCompleted(sessions);
   return Success();
}


} // namesapce sessions
} // namespace admin
} // namespace rstudio
