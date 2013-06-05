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

#include <iostream>

#include <boost/function.hpp>
#include <boost/foreach.hpp>

#include <core/Log.hpp>
#include <core/Error.hpp>
#include <core/DateTime.hpp>

#include <monitor/http/Server.hpp>
#include <monitor/metrics/MetricStream.hpp>

using namespace core;

namespace monitor {

namespace {

void logMetricToStream(const metrics::Metric& metric, std::ostream& ostr)
{
   ostr << metric.scope() << "::" << metric.name() << " " << metric.value()
        << metric.unit() << " "
        << date_time::millisecondsSinceEpoch(metric.timestamp())
        << std::endl;
}


} // anonymous namespace

MetricBackend stderrBackend()
{
   return MetricBackend(boost::bind(logMetricToStream,
                                    _1, boost::ref(std::cerr)),
                        boost::function<void()>());
}


Error run(const std::string& socketPath,
          const std::string& sharedSecret,
          const std::vector<MetricCollector>& collectors,
          const std::vector<MetricBackend>& backends)
{
   // create a metrics stream and a convenience alias for the insert function
   using namespace metrics;
   MetricStream metricStream;
   MetricHandler recordMetric = bind(&MetricStream::insert, &metricStream, _1);

   // create a metrics server so other processes can send us metrics
   // (hook it up directly to the metric stream)
   monitor::http::Server server("RStudio Monitor",
                                FilePath(socketPath),
                                sharedSecret,
                                recordMetric);

   // add scanners
   BOOST_FOREACH(const MetricCollector& collector, collectors)
   {
      server.addPeriodicWork(boost::bind(collector.collect, recordMetric),
                             collector.interval);
   }

   // add collectors
   BOOST_FOREACH(const MetricBackend& backend, backends)
   {
      // connect to the metrics stream
      metricStream.connect(backend.dispatch);

      // arrange for periodic polling
      if (backend.poll)
         server.addPeriodicWork(backend.poll, boost::posix_time::seconds(1));
   }

   // run the server
   return server.run();
}


} // namespace monitor

