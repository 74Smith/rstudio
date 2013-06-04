/*
 * Client.hpp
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

#include <monitor/rrd/RRDTool.hpp>
#include <monitor/graphite/Graphite.hpp>

namespace core {
   class Error;
}

namespace monitor {

struct Configuration
{
   // function to scan the system for metrics
   boost::function<std::vector<metrics::Metric>()> metricsScanner;

   // interval upon which to call metricsScanner
   boost::posix_time::time_duration metricsScanInterval;

   // domain socket exposed by the monitor for other processes to send metrics
   std::string metricsSocket;

   // function to transform metrics into RRD commands
   rrd::MetricToCommands metricToRRDCommands;

   // address of graphite server (including port)
   std::string graphiteServer;

   // function to transform metrics into Graphite commands
   graphite::MetricToCommands metricToGraphiteCommands;
};

core::Error run(const Configuration& config);

} // namespace monitor

#endif // MONITOR_MONITOR_HPP

