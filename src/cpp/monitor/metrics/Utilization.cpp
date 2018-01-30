/*
 * Utilization.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <monitor/metrics/Utilization.hpp>

#include <numeric>

#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/BoostThread.hpp>

#include <core/system/PosixSystem.hpp>

#include <monitor/metrics/Collector.hpp>
#include <monitor/metrics/ProcessInfo.hpp>

#include <session/SessionPidToContext.hpp>

using namespace rstudio::core;
using namespace rstudio::monitor::metrics;

namespace rstudio {
namespace monitor {
namespace metrics {

namespace {

bool isActiveSession(const monitor::metrics::ProcessInfo& proc)
{
   // filter out processes that are not rsession
   if (proc.name() != "rsession")
      return false;

   // filter out zombies, indicating that the process has terminated
   // but its parent has not waited on it for some reason
   if (proc.state() == "Z")
      return false;

   // get the process username - if it can not be obtained
   // do not report the session as it is not valid
   std::string username;
   Error error = proc.username(&username);
   if (error)
      return false;

   // filter out child/derivative sessions
   std::vector<std::string> arguments = proc.arguments();
   std::string sessionId;
   bool success = getProcessArgument(arguments, "-s", &sessionId);

   if (!success)
   {
      // could not get project or session value
      // this should only occur in single session mode as the session
      // is not started with a session id or project id
      // this process is only an active session if the pids match
     pid_t pid = session::readSingleSessionPid(username);
     if (pid != proc.pid())
        return false;
   }
   else
   {
      // get the pid for this (multi) session
      // if the pid does not match that of this process, it is not an active session
      pid_t pid = session::findSessionPid(sessionId, username);
      if (pid != proc.pid())
         return false;
   }

   return true;
}

} // anonymous namespace

std::vector<monitor::metrics::ProcessInfo> getActiveSessions()
{
   // get process info
   return getProcessesByFilter(isActiveSession);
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

