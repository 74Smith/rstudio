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

void collectSystemMetrics(const MetricHandler& metricHandler,
                          const MultiMetricHandler& multiMetricHandler);

void collectRSessionMetrics(const MetricHandler& metricHandler,
                            const MultiMetricHandler& multiMetricHandler);


} // namespace metrics
} // namespace monitor

#endif // MONITOR_METRICS_COLLECTOR_HPP

