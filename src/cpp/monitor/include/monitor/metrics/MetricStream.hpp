/*
 * MetricStream.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef MONITOR_METRIC_METRIC_STREAM_HPP
#define MONITOR_METRIC_METRIC_STREAM_HPP

#include <queue>
#include <vector>

#include <boost/function.hpp>
#include <boost/utility.hpp>
#include <boost/signals.hpp>

#include <monitor/metrics/Metric.hpp>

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
   typedef boost::signal<void(const Metric&)> MetricSignal;
   boost::signals::connection connect(const MetricHandler& handler)
   {
      return metricSignal_.connect(handler);
   }

   // connect a signal to receive notifications of multi metrics
   typedef boost::signal<void(const MultiMetric&)> MultiMetricSignal;
   boost::signals::connection connect(const MultiMetricHandler& handler)
   {
      return multiMetricSignal_.connect(handler);
   }

private:
   MetricSignal metricSignal_;
   MultiMetricSignal multiMetricSignal_;
};


} // namespace metrics
} // namespace monitor

#endif // MONITOR_METRIC_METRIC_STREAM_HPP

