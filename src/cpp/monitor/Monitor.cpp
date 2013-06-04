/*
 * Monitor.cpp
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

#include <monitor/Monitor.hpp>

#include <boost/function.hpp>
#include <boost/foreach.hpp>

#include <core/Log.hpp>
#include <core/Error.hpp>

#include <monitor/http/Server.hpp>
#include <monitor/rrd/RRDTool.hpp>
#include <monitor/metrics/MetricStream.hpp>

using namespace core;

namespace monitor {

namespace {

// scan for metrics and add them to  the metric stream
void performMetricsScan(
      boost::function<std::vector<metrics::Metric>()> metricsScanner,
      metrics::MetricStream* pMetricStream)
{
   std::vector<metrics::Metric> metrics = metricsScanner();
   BOOST_FOREACH(const metrics::Metric& metric, metrics)
   {
      pMetricStream->insert(metric);
   }
}

} // anonymous namespace

Error run(const Configuration& config)
{
   using namespace boost;
   using namespace monitor::rrd;
   using namespace monitor::metrics;

   // create a metrics stream
   MetricStream metricStream;

   // create a metrics server so other processes can send us metrics
   // (hook it up directly to the metric stream)
   monitor::http::Server server(
                            "RStudio Monitor",
                            FilePath(config.metricsSocket),
                            bind(&MetricStream::insert, &metricStream, _1));

   // periodically execute direct scan for metrics
   if (config.metricsScanner)
   {
      server.addPeriodicWork(
            bind(performMetricsScan, config.metricsScanner, &metricStream),
            config.metricsScanInterval);
   }

   // start rrdtool, register it as a metrics handler, and arrange for
   // it to be called periodically to poll the rrdtool child process
   RRDTool rrdTool;
   if (config.metricToRRDCommands)
   {
      Error error = rrdTool.initialize();
      if (error)
         return error;

      metricStream.connect(bind(&RRDTool::submitMetric, &rrdTool,
                                _1, config.metricToRRDCommands));

      server.addPeriodicWork(bind(&RRDTool::poll, &rrdTool),
                             posix_time::milliseconds(250));
   }


   // initialize graphite, register it as a metrics handler, and arrange for
   // it to be called periodically to process network io







   // run the server
   return server.run();
}


} // namespace monitor

