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
#include <core/FilePath.hpp>
#include <core/Error.hpp>
#include <core/DateTime.hpp>

#include <monitor/events/EventDatabase.hpp>
#include <monitor/http/Server.hpp>
#include <monitor/metrics/MetricStream.hpp>

using namespace core;

namespace monitor {

namespace {

void logMetricToStream(const metrics::Metric& metric, std::ostream& ostr)
{
   metrics::MetricData data = metric.data();
   ostr << metric.scope() << "::" << data.name << " " << data.value
        << metric.unit() << " "
        << metric.timestamp()
        << std::endl;
}

void logMultiMetricToStream(const metrics::MultiMetric& metric,
                            std::ostream& ostr)
{
   ostr << metric.scope() << std::endl;
   BOOST_FOREACH(const metrics::MetricData& data, metric.data())
   {
      ostr << "   " << data.name << "=" << data.value << std::endl;
   }
   ostr << metric.unit() << " " << metric.timestamp() << std::endl;
}


} // anonymous namespace

MetricBackend stderrBackend()
{
   return MetricBackend(boost::bind(logMetricToStream,
                                    _1, boost::ref(std::cerr)),
                        boost::bind(logMultiMetricToStream,
                                    _1, boost::ref(std::cerr)),
                        boost::function<void()>());
}


Error run(const std::string& socketPath,
          const std::string& sharedSecret,
          const std::vector<MetricBackend>& backends,
          const core::FilePath& logDirectory,
          const core::FilePath& eventsDirectory)
{
   // create a metrics stream and a convenience alias for the insert function
   using namespace metrics;
   MetricStream metricStream;
   MetricHandler recordMetric = bind(&MetricStream::insert, &metricStream, _1);
   MultiMetricHandler recordMultiMetric = bind(&MetricStream::insertMulti,
                                               &metricStream, _1);

   // create an event database and a convenience alias
   EventDatabase eventDatabase(eventsDirectory);
   boost::function<void(const Event&)> eventHandler =
                           bind(&EventDatabase::insert, &eventDatabase, _1);

   // create a metrics server so other processes can send us metrics
   // (hook it up directly to the metric stream)
   monitor::http::Server server("RStudio Monitor",
                                FilePath(socketPath),
                                sharedSecret,
                                recordMetric,
                                recordMultiMetric,
                                logDirectory,
                                eventHandler);

   // add backends
   BOOST_FOREACH(const MetricBackend& backend, backends)
   {
      // connect to the metrics stream
      metricStream.connect(backend.dispatch);
      metricStream.connect(backend.dispatchMulti);

      // arrange for periodic polling
      if (backend.poll)
         server.addPeriodicWork(backend.poll, boost::posix_time::seconds(1));
   }

   // register the server's log writer as a global log writer
   core::system::addLogWriter(server.logWriter());

   // run the server
   return server.run();
}


} // namespace monitor

