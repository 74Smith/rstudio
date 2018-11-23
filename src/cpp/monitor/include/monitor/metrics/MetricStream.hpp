/*
 * MetricStream.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_METRIC_METRIC_STREAM_HPP
#define MONITOR_METRIC_METRIC_STREAM_HPP

#include <queue>
#include <vector>

#include <boost/function.hpp>
#include <boost/utility.hpp>

#include <core/BoostSignals.hpp>

#include <monitor/metrics/Metric.hpp>

namespace rstudio {
namespace monitor {
namespace metrics {

class MetricStream : boost::noncopyable
{
public:
   // insert a metric into the stream
   void insert(const Metric& metric)
   {
      metricSignal_(metric);
   }

   // insert a multi metric into the stream
   void insertMulti(const MultiMetric& metric)
   {
      multiMetricSignal_(metric);
   }

   // connect a signal to receive notifications of metrics
   typedef RSTUDIO_BOOST_SIGNAL<void(const Metric&)> MetricSignal;
   RSTUDIO_BOOST_CONNECTION connect(const MetricHandler& handler)
   {
      return metricSignal_.connect(handler);
   }

   // connect a signal to receive notifications of multi metrics
   typedef RSTUDIO_BOOST_SIGNAL<void(const MultiMetric&)> MultiMetricSignal;
   RSTUDIO_BOOST_CONNECTION connect(const MultiMetricHandler& handler)
   {
      return multiMetricSignal_.connect(handler);
   }

private:
   MetricSignal metricSignal_;
   MultiMetricSignal multiMetricSignal_;
};


} // namespace metrics
} // namespace monitor
} // namespace rstudio

#endif // MONITOR_METRIC_METRIC_STREAM_HPP

