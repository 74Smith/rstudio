/*
 * Utilization.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_METRICS_UTILIZATION_HPP
#define MONITOR_METRICS_UTILIZATION_HPP

#include <vector>

namespace rstudio {
namespace monitor {
namespace metrics {

class ProcessInfo;

struct SystemUtilization
{
   SystemUtilization()
      : activeSessions(0),
        cpuPercent(0),
        memoryPercent(0),
        swapPercent(0),
        loadAverage(0),
        numCpus(0),
        totalMemory(0)
   {
   }

   int activeSessions;
   double cpuPercent;
   double memoryPercent;
   double swapPercent;
   double loadAverage;
   int numCpus;
   double totalMemory;
};

std::vector<monitor::metrics::ProcessInfo> getActiveSessions();

SystemUtilization getSystemUtilization();

} // namespace metrics
} // namespace monitor
} // namespace rstudio

#endif // MONITOR_METRICS_UTILIZATION_HPP

