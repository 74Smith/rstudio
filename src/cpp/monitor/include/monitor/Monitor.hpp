/*
 * Monitor.hpp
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

#ifndef MONITOR_MONITOR_HPP
#define MONITOR_MONITOR_HPP

#include <string>

#include <boost/date_time/time_duration.hpp>

#include <monitor/metrics/Metric.hpp>

namespace core {
   class Error;
   class FilePath;
}

namespace monitor {

// back end collector of metrics
struct MetricBackend
{
   MetricBackend(metrics::MetricHandler dispatch,
                 metrics::MultiMetricHandler dispatchMulti,
                 boost::function<void()> poll)
      : dispatch(dispatch), dispatchMulti(dispatchMulti), poll(poll)
   {
   }

   metrics::MetricHandler dispatch;
   metrics::MultiMetricHandler dispatchMulti;
   boost::function<void()> poll;
};

// create stderr backend
MetricBackend stderrBackend();


core::Error run(const std::string& socketPath,
                const std::string& sharedSecret,
                const std::vector<MetricBackend>& backends,
                const core::FilePath& logDirectory,
                const core::FilePath& eventsDirectory);

} // namespace monitor

#endif // MONITOR_MONITOR_HPP

