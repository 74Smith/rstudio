/*
 * Utilization.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_METRICS_UTILIZATION_HPP
#define MONITOR_METRICS_UTILIZATION_HPP

namespace core {
   class FilePath;
}

namespace monitor {
namespace metrics {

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

SystemUtilization getSystemUtilization(
                              const core::FilePath& sysUtilizationPath,
                              const core::FilePath& monitorDataPath);

} // namespace metrics
} // namespace monitor

#endif // MONITOR_METRICS_UTILIZATION_HPP

