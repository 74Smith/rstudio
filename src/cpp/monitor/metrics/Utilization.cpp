/*
 * Utilization.cpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
 *
 */

#include <monitor/metrics/Utilization.hpp>

#include <numeric>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <core/BoostThread.hpp>

#include <core/system/PosixSystem.hpp>

#include <server_core/sessions/ActiveSessions.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

#include <monitor/metrics/Collector.hpp>
#include <monitor/metrics/ProcessInfo.hpp>

using namespace rstudio::core;
using namespace rstudio::monitor::metrics;

namespace rstudio {
namespace monitor {
namespace metrics {

std::vector<ProcessInfo> getActiveSessions()
{
   std::vector<ProcessInfo> procs;

   std::vector<server_core::sessions::SessionInfo> sessionInfos;
   Error error = server_core::sessions::getActiveSessions(&sessionInfos);
   if (error)
   {
      LOG_ERROR(error);
      return procs;
   }

   for (const server_core::sessions::SessionInfo& sessionInfo : sessionInfos)
   {
      procs.emplace_back(sessionInfo.pid);
   }

   return procs;
}

SystemUtilization getSystemUtilization()
{
   // struct to return
   SystemUtilization util;

   // active sessions
   util.activeSessions = getActiveSessions().size();

   // load average and number of cpus
   core::system::SysInfo sysInfo;
   Error error = core::system::systemInformation(&sysInfo);
   if (error)
      LOG_ERROR(error);
   util.loadAverage = sysInfo.load1;
   util.numCpus = sysInfo.cores;

   // cpu percent
   std::vector<double> t1, t2;
   error = systemCpuData(&t1);
   if (error)
      LOG_ERROR(error);
   boost::this_thread::sleep(boost::posix_time::milliseconds(100));
   error = systemCpuData(&t2);
   if (error)
      LOG_ERROR(error);
   double t1All = std::accumulate(t1.begin(), t1.end(), 0.0);
   double t1Busy = t1All - t1[kCpuIdle];
   double t2All = std::accumulate(t2.begin(), t2.end(), 0.0);
   double t2Busy = t2All - t2[kCpuIdle];
   if (t2Busy <= t1Busy)
   {
      util.cpuPercent = 0.0;
   }
   else
   {
      double busyDelta = t2Busy - t1Busy;
      double allDelta = t2All - t1All;
      double busyPerc = (busyDelta / allDelta) * 100;
      util.cpuPercent = round(busyPerc * 100) / 100;
   }

   SystemMemoryData memData;
   error = systemMemoryData(&memData);
   if (error)
      LOG_ERROR(error);

   util.memoryPercent = round(memData.percent * 100) / 100;
   util.totalMemory = memData.total;
   util.swapPercent = round(memData.swapPercent * 100) / 100;

   return util;
}

} // namespace metrics
} // namespace monitor
} // namespace rstudio

