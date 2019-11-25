/*
 * Collector.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_METRICS_COLLECTOR_HPP
#define MONITOR_METRICS_COLLECTOR_HPP

#include <boost/asio/io_service.hpp>

#include <monitor/metrics/Metric.hpp>
#include <monitor/metrics/Utilization.hpp>

namespace rstudio {
namespace monitor {
namespace metrics {

extern const int kCpuUser;
extern const int kCpuNice;
extern const int kCpuSystem;
extern const int kCpuIdle;
extern const int kCpuIowait;
extern const int kCpuIrq;
extern const int kCpuSoftirq;
core::Error systemCpuData(std::vector<double>* pData);


struct SystemMemoryData
{
   SystemMemoryData()
      : total(0), available(0), used(0), percent(0),
        swapTotal(0), swapAvailable(0), swapUsed(0), swapPercent(0)
   {
   }

   double total;
   double available;
   double used;
   double percent;
   double swapTotal;
   double swapAvailable;
   double swapUsed;
   double swapPercent;
};

core::Error systemMemoryData(SystemMemoryData* pMemoryData);


void collectSystemMetrics(const MultiMetricHandler& multiMetricHandler);

void collectRSessionMetrics(boost::asio::io_service& ioService,
                            const MetricHandler& metricHandler,
                            const MultiMetricHandler& multiMetricHandler);


} // namespace metrics
} // namespace monitor
} // namespace rstudio

#endif // MONITOR_METRICS_COLLECTOR_HPP

