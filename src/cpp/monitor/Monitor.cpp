/*
 * Monitor.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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
#include <core/FileSerializer.hpp>

#include <core/http/Util.hpp>

#include <monitor/events/EventDatabase.hpp>
#include <monitor/http/Server.hpp>
#include <monitor/metrics/MetricStream.hpp>
#include <monitor/metrics/Collector.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace monitor {

namespace {

void logMetricToStream(const metrics::Metric& metric, std::ostream& ostr)
{
   metrics::MetricData data = metric.data();
   ostr << metric.scope() << "::" << data.name << " " << data.value;
   if (!metric.unit().empty())
      ostr << " (" << metric.unit() << ")";
   ostr << " - " << metric.timestamp() << std::endl;
}

void logMultiMetricToStream(const metrics::MultiMetric& metric,
                            std::ostream& ostr)
{
   ostr << metric.scope();
   if (!metric.unit().empty())
      ostr << " (" << metric.unit() << ")";
   ostr << " - " << metric.timestamp() << std::endl;
   BOOST_FOREACH(const metrics::MetricData& data, metric.data())
   {
      ostr << "   " << data.name << "=" << data.value << std::endl;
   }
}

// TODO: output coalescing (too chatty otherwise)
// TODO: gzip compression/rotation
// TODO: log input only or input and output
// TODO: is the option name right? (monitor-audit-commands)
// TODO: other related renaming
// TODO: documentaiton / jsonlite examples
// TODO: streaming via custom executable

void logCommand(const audit::ConsoleAction& action,
                const FilePath& commandsDirectory)
{
   // bail if there is no commands directory
   if (commandsDirectory.empty())
      return;



   /*
   // calculate desination file path
   std::string username = core::http::util::urlEncode(command.username);
   FilePath logFilePath = commandsDirectory.childPath(username);

   // build log entry
   std::ostringstream ostr;
   ostr << std::fixed << std::setprecision(0)
        << command.timestamp << ":" << command.command << std::endl;

   // append the log entry
   Error error = core::appendToFile(logFilePath, ostr.str());
   if (error)
      LOG_ERROR(error);
   */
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
          bool rstudioSessionMetrics,
          const std::vector<MetricBackend>& backends,
          const core::FilePath& logDirectory,
          const core::FilePath& eventsDirectory,
          const core::FilePath& commandsDirectory,
          const core::FilePath& rrdtoolPath,
          const core::FilePath& rrdDataPath)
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


   // create a command handler
   boost::function<void(const audit::ConsoleAction&)> commandHandler =
                           bind(logCommand, _1, commandsDirectory);

   // create a metrics server so other processes can send us metrics
   // (hook it up directly to the metric stream)
   monitor::http::Server server("RStudio Monitor",
                                FilePath(socketPath),
                                sharedSecret,
                                recordMetric,
                                recordMultiMetric,
                                logDirectory,
                                eventHandler,
                                commandHandler,
                                rrdtoolPath,
                                rrdDataPath);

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

   // collect system and rsession metrics once a minute
#ifndef __APPLE__
   server.addPeriodicWork(boost::bind(collectSystemMetrics, recordMultiMetric),
                          boost::posix_time::seconds(60),
                          false);
   if (rstudioSessionMetrics)
   {
      server.addPeriodicWork(boost::bind(collectRSessionMetrics,
                              recordMetric, recordMultiMetric),
                              boost::posix_time::seconds(60),
                              false);
   }
#endif

   // run the server
   return server.run();
}


} // namespace monitor
} // namespace rstudio

