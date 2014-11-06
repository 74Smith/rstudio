/*
 * Collector.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_METRICS_COLLECTOR_HPP
#define MONITOR_METRICS_COLLECTOR_HPP

#include <monitor/metrics/Metric.hpp>
#include <monitor/metrics/Utilization.hpp>

namespace monitor {
namespace metrics {

SystemUtilization getSystemUtilization();

extern const int kCpuUser;
extern const int kCpuNice;
extern const int kCpuSystem;
extern const int kCpuIdle;
extern const int kCpuIowait;
extern const int kCpuIrq;
extern const int kCpuSoftirq;
core::Error systemCpuData(std::vector<double>* pData);

void collectSystemMetrics(const MultiMetricHandler& multiMetricHandler);

void collectRSessionMetrics(const MetricHandler& metricHandler,
                            const MultiMetricHandler& multiMetricHandler);


} // namespace metrics
} // namespace monitor

#endif // MONITOR_METRICS_COLLECTOR_HPP

