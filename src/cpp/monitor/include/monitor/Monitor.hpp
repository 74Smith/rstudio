/*
 * Monitor.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_MONITOR_HPP
#define MONITOR_MONITOR_HPP

#include <string>

#include <boost/date_time/time_duration.hpp>

#include <monitor/metrics/Metric.hpp>

namespace rstudio {
namespace core {
   class Error;
   class FilePath;
}
}

namespace rstudio {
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
                bool rstudioSessionMetrics,
                const std::vector<MetricBackend>& backends,
                const core::FilePath& logDirectory,
                const core::FilePath& eventsDirectory,
                const core::FilePath& commandsDirectory,
                const core::FilePath& rrdtoolPath,
                const core::FilePath& rrdDataPath);

} // namespace monitor
} // namespace rstudio

#endif // MONITOR_MONITOR_HPP

