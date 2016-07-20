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
#include <boost/format.hpp>

#include <core/Log.hpp>
#include <core/FilePath.hpp>
#include <core/Error.hpp>
#include <core/DateTime.hpp>
#include <core/FileSerializer.hpp>
#include <core/SafeConvert.hpp>

#include <core/http/Util.hpp>

#include <monitor/gzlog/gzlog.h>

#include <monitor/audit/AuditConstants.hpp>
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


bool isLogFileAtLimit(const core::FilePath& logFilePath, int limit)
{
   // convert int to uintmax_t
   using namespace boost;
   boost::uintmax_t limitMb;
   try
   {
      limitMb = numeric_cast<boost::uintmax_t>(limit);
   }
   catch(numeric::bad_numeric_cast e)
   {
      format fmt("Bad console log file limit: %1% (%2%)");
      std::string msg = str(fmt % limit % e.what());
      LOG_ERROR_MESSAGE(msg);
      return true;
   }

   // zero means no limit
   if (limitMb == 0)
      return false;

   // check for limit 
   boost::uintmax_t kLogMax = limitMb*1024U*1024U;
   boost::uintmax_t logFileSize = logFilePath.size();
   return logFileSize >= kLogMax;
}

std::string csvString(std::string str)
{
   boost::algorithm::replace_all(str, "\n", "\\n");
   boost::algorithm::replace_all(str, "\"", "\"\"");
   return "\"" + str + "\"";
}

std::string doubleStringNoDecimals(double value)
{
    std::ostringstream ostr;
    ostr << std::fixed << std::setprecision(0) << value;
    return ostr.str();
}

std::string consoleActionToCsv(const audit::ConsoleAction& action)
{
   std::vector<std::string> fields;
   fields.push_back(action.sessionId);
   fields.push_back(csvString(action.project));
   fields.push_back(doubleStringNoDecimals(action.pid));
   fields.push_back(csvString(action.username));
   fields.push_back(doubleStringNoDecimals(action.timestamp));
   fields.push_back(audit::consoleActionTypeToString(action.type));
   fields.push_back(csvString(action.data));
   return boost::algorithm::join(fields, ", ");
}



std::string eventToCsv(const monitor::Event& event)
{
   std::vector<std::string> fields;
   fields.push_back(doubleStringNoDecimals(event.pid()));
   fields.push_back(csvString(event.username()));
   fields.push_back(doubleStringNoDecimals(
               date_time::millisecondsSinceEpoch(event.timestamp())));
   fields.push_back(monitor::eventScopeAndIdAsString(event));
   fields.push_back(csvString(event.data()));
   return boost::algorithm::join(fields, ", ");
}

json::Object eventToJsonLogEntry(const monitor::Event& event)
{
   json::Object entryJson;
   entryJson["pid"] = static_cast<boost::int64_t>(event.pid());
   entryJson["username"] = event.username();
   entryJson["timestamp"] = static_cast<boost::int64_t>(
         date_time::millisecondsSinceEpoch(event.timestamp()));
   entryJson["type"] = monitor::eventScopeAndIdAsString(event);
   entryJson["data"] = event.data();
   return entryJson;
}


void appendToLogFile(const std::string& logFilePath,
                     const std::string& data,
                     bool compress)
{
    // compress if requested
    if (compress)
    {
        // open the file
        gzlog* log = ::gzlog_open(const_cast<char*>(logFilePath.c_str()));
        if (log == NULL)
        {
           LOG_ERROR_MESSAGE("Unable to open console audit log file");
           return;
        }

        // write
        int res = ::gzlog_write(log, (void*)(data.data()), data.length());
        if (res != 0)
        {
           std::string err;
           if (res == -1)
              err = "File I/O";
           else if (res == -2)
              err = "Memory allocation";
           else if (res == -3)
              err = "Invalid log pointer";
           else
              err = "Unknown";
           LOG_ERROR_MESSAGE(err + " error writing to console audit log file " +
                             logFilePath);
           return;
        }

        // close
        res = ::gzlog_close(log);
        if (res != 0)
        {
           std::string err;
           if (res == -3)
              err = "Invalid log pointer";
           else
              err = "Unknown";
           LOG_ERROR_MESSAGE(err + " error closing console audit log file");
        }
    }
    // write without compression
    else
    {
        // write without compression
        Error error = core::appendToFile(FilePath(logFilePath), data);
        if (error)
           LOG_ERROR(error);
    }
}

void logConsoleAction(const audit::ConsoleAction& action,
                      const AuditOptions& options)
{
   // bail if we aren't auditing
   if (options.auditRConsole == kAuditRConsoleNone)
   {
      return;
   }

   // bail for input only filter
   if (options.auditRConsole == kAuditRConsoleInput &&
       action.type != kConsoleActionInput)
   {
      return;
   }

   // path to user's file. capture a "base path" that we send to our
   // append function (the gzlog library will automatically add a .gz
   // extension to the base path). also record the logFilePath that
   // will actually be written to disk for existence/size checking
   bool isCsv = options.auditRConsoleFormat == AuditRecordCsv;
   std::string ext = isCsv ? ".csv" : ".jsonl";
   std::string logFile = action.username + ext;
   std::string logFileBasePath = options.rConsolePath.childPath(logFile).absolutePath();
   FilePath logFilePath(options.auditRConsoleCompress ? logFileBasePath + ".gz" : logFileBasePath);

   // bail if it's at the limit
   if (isLogFileAtLimit(logFilePath, options.auditRConsoleUserLimitMb))
   {
      return;
   }

   // if it's a csv then ensure it exists and has a header
   if (isCsv && !logFilePath.exists())
   {
       std::string header = "session_id, project, pid, username, "
                            "timestamp, type, data\n";
       appendToLogFile(logFileBasePath, header, options.auditRConsoleCompress);
   }

   // get data to append
   std::string data;
   if (isCsv)
      data = consoleActionToCsv(action);
   else
      data = json::write(audit::consoleActionToJsonLogEntry(action));
   data += "\n";

   // append the data
   appendToLogFile(logFileBasePath, data, options.auditRConsoleCompress);

   // check for the limit and log a warning if we've reached it
   if (isLogFileAtLimit(logFilePath, options.auditRConsoleUserLimitMb))
   {
      boost::format fmt("R Console log file %1% has reached size limit of "
                        "%2% mb so no further console actions will be logged "
                        "for user %3% until the log file is removed/rotated.");
      std::string msg = boost::str(fmt % logFilePath.absolutePath()
                                       % options.auditRConsoleUserLimitMb
                                       % action.username);
      LOG_WARNING_MESSAGE(msg);
   }

}

void logSessionEvent(const Event& event, const AuditOptions& options)
{
   // bail if auditing is disabled
   if (!options.auditRSessions)
      return;

   // determine log file path
   bool isCsv = options.auditRSessionsFormat == AuditRecordCsv;
   std::string ext = isCsv ? ".csv" : ".jsonl";
   std::string logFile = "r-sessions" + ext;
   FilePath logFilePath = options.rSessionsPath.childPath(logFile);

   // bail if it's at the limit
   if (isLogFileAtLimit(logFilePath, options.auditRSessionsLimitMb))
   {
      return;
   }

   // if it's a csv then ensure it exists and has a header
   if (isCsv && !logFilePath.exists())
   {
       std::string header = "pid, username, timestamp, type, data\n";
       appendToLogFile(logFilePath.absolutePath(), header, false);
   }

   // get data to append
   std::string data;
   if (isCsv)
      data = eventToCsv(event);
   else
      data = json::write(eventToJsonLogEntry(event));

   data += "\n";

   // append the data
   appendToLogFile(logFilePath.absolutePath(), data, false);

   // check for the limit and log a warning if we've reached it
   if (isLogFileAtLimit(logFilePath, options.auditRSessionsLimitMb))
   {
      boost::format fmt("R sessions log file %1% has reached size limit of "
                        "%2% mb so no further session actions will be logged "
                        "until the log file is removed/rotated.");
      std::string msg = boost::str(fmt % logFilePath.absolutePath()
                                       % options.auditRSessionsLimitMb);
      LOG_WARNING_MESSAGE(msg);
   }
}

void handleEvent(const Event& event,
                 const AuditOptions& auditOptions,
                 EventDatabase* pEventDatabase)
{
   pEventDatabase->insert(event);

   logSessionEvent(event, auditOptions);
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
          const AuditOptions& auditOptions,
          const core::FilePath& rrdtoolPath,
          const core::FilePath& rrdDataPath)
{
   // create a metrics stream and a convenience alias for the insert function
   using namespace metrics;
   MetricStream metricStream;
   MetricHandler recordMetric = bind(&MetricStream::insert, &metricStream, _1);
   MultiMetricHandler recordMultiMetric = bind(&MetricStream::insertMulti,
                                               &metricStream, _1);

   // create an event database and hookup the event handler (for both the
   // event database and for session auditing if that's enabled)
   EventDatabase eventDatabase(eventsDirectory);
   boost::function<void(const Event&)> eventHandler =
                           bind(handleEvent, _1, auditOptions, &eventDatabase);


   // create a console handler
   boost::function<void(const audit::ConsoleAction&)> consoleHandler =
                           bind(logConsoleAction, _1, auditOptions);

   // create a metrics server so other processes can send us metrics
   // (hook it up directly to the metric stream)
   monitor::http::Server server("RStudio Monitor",
                                FilePath(socketPath),
                                sharedSecret,
                                recordMetric,
                                recordMultiMetric,
                                logDirectory,
                                eventHandler,
                                consoleHandler,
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

