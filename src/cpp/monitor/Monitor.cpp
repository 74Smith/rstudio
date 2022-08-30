/*
 * Monitor.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <monitor/Monitor.hpp>

#include <iostream>

#include <boost/function.hpp>
#include <boost/foreach.hpp>
#include <boost/format.hpp>
#include <boost/iostreams/device/file.hpp>
#include <boost/iostreams/filtering_stream.hpp>
#include <boost/iostreams/filter/gzip.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/Log.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/Error.hpp>
#include <core/DateTime.hpp>
#include <shared_core/DateTime.hpp>
#include <core/FileSerializer.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/text/CsvParser.hpp>

#include <core/http/Util.hpp>

#include <monitor/gzlog/gzlog.h>

#include <monitor/audit/AuditConstants.hpp>
#include <monitor/events/EventDatabase.hpp>
#include <monitor/http/Server.hpp>
#include <monitor/metrics/MetricStream.hpp>
#include <monitor/metrics/Collector.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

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
   catch (numeric::bad_numeric_cast& e)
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
   boost::uintmax_t logFileSize = logFilePath.getSize();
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

bool timestampFromRecord(const std::string& fileType,
                         const std::string& record,
                         bool isConsoleLog,
                         boost::posix_time::ptime* pTime)
{
   if (fileType == ".csv")
   {
      std::vector<std::string> fields;
      text::parseCsvLine(record.begin(), record.end(), true, &fields);

      if ((isConsoleLog && fields.size() < 5) ||
          (!isConsoleLog && fields.size() < 3))
         return false;

      std::string field = isConsoleLog ? fields[4] : fields[2];
      int64_t milliseconds = safe_convert::stringTo<int64_t>(string_utils::trimWhitespace(field), 0);
      if (milliseconds == 0)
         return false;

      *pTime = date_time::timeFromMillisecondsSinceEpoch(milliseconds);
   }
   else
   {
      json::Value val;
      if (val.parse(record) || !val.isObject())
      {
         return false;
      }

      json::Object obj = val.getObject();

      int64_t milliseconds;
      Error error = json::readObject(obj, "timestamp", milliseconds);
      if (error)
      {
         LOG_ERROR(error);
         return false;
      }

      *pTime = date_time::timeFromMillisecondsSinceEpoch(milliseconds);
   }

   return true;
}


void timestampsFromFile(const FilePath& logFilePath,
                        const std::string& fileType,
                        bool isConsoleLog,
                        bool compressed,
                        boost::posix_time::ptime* pBeginTime,
                        boost::posix_time::ptime* pEndTime)
{
   // read the timestamp for the first and last records in the file
   boost::iostreams::file_source file(logFilePath.getAbsolutePath(), std::ios_base::in | std::ios_base::binary);
   boost::iostreams::filtering_istream filter;

   // apply gzip decompression on the file (if necessary)
   if (compressed)
      filter.push(boost::iostreams::gzip_decompressor());

   filter.push(file);

   // read the first line of the file (2nd for csv) which contains the first record
   std::string record;
   std::getline(filter, record);
   if (fileType == ".csv")
      std::getline(filter, record);

   // get the first record's timestamp - if for some reason we cannot retrieve it
   // we will just mark it as now
   boost::posix_time::ptime firstRecordTime = boost::posix_time::microsec_clock::universal_time();
   if (!timestampFromRecord(fileType, record, isConsoleLog, &firstRecordTime))
   {
      LOG_ERROR_MESSAGE("Could not get timestamp from first record in " + logFilePath.getAbsolutePath());

      *pBeginTime = firstRecordTime;
      *pEndTime = firstRecordTime;
      return;
   }

   // get the final record time by checking the file modified timestamp
   // we use this heuristic because it is much, much more performant
   // than attempting to read the entire file to get to the last line
   boost::posix_time::ptime lastRecordTime = core::date_time::timeFromStdTime(logFilePath.getLastWriteTime());

   // if the last record time is somehow less than the start time
   // (for example, if the modified time was mucked with or not available on this filesystem)
   // then set it to the current time (as it should be "close enough" to the truth)
   if (lastRecordTime < firstRecordTime)
      lastRecordTime = boost::posix_time::microsec_clock::universal_time();

   *pBeginTime = firstRecordTime;
   *pEndTime = lastRecordTime;
}

void rotateLogFile(const FilePath& logFilePath,
                   const std::string& fileType,
                   bool isConsoleLog,
                   bool compressed,
                   int numMonthsToKeep)
{
   // get the first and last timestamps present in the file's records
   boost::posix_time::ptime beginTime;
   boost::posix_time::ptime endTime;
   timestampsFromFile(logFilePath, fileType, isConsoleLog, compressed, &beginTime, &endTime);

   // format the dates as YYYY-MM (e.g. 2019-05)
   std::string beginTimeStr = date_time::format(beginTime, "%Y-%m");
   std::string endTimeStr = date_time::format(endTime, "%Y-%m");

   // create the rotated file name
   std::string fullFileName = logFilePath.getFilename();
   std::string fileName = fullFileName;
   std::string extension;
   std::size_t pos = fileName.find('.');
   if (pos != std::string::npos)
   {
      extension = fileName.substr(pos + 1);
      fileName = fileName.substr(0, pos);
   }
   int64_t curMilliseconds = static_cast<int64_t>(date_time::millisecondsSinceEpoch());
   std::string curTime = safe_convert::numberToString(curMilliseconds);
   std::string rotatedName = fileName + "." +
                             beginTimeStr + "." +
                             endTimeStr + "." +
                             curTime + "." +
                             extension;

   // rotate the file
   FilePath rotatedFile = logFilePath.getParent().completeChildPath(rotatedName);
   logFilePath.move(rotatedFile, FilePath::MoveDirect);

   // delete old files with the same filename, only keeping the specified number of months
   // we go off the final timestamp in the filename (as opposed to the first), since
   // each file encompasses a range of months, and we only drop files as a whole
   // (we will not split files to remove old data)
   std::vector<FilePath> files;
   Error error = logFilePath.getParent().getChildren(files);
   if (error)
   {
      LOG_ERROR(error);
      LOG_ERROR_MESSAGE("Can not delete old audit log files in " + logFilePath.getParent().getAbsolutePath());
      return;
   }

   // get the current date, and subtract out the number of months to keep
   boost::gregorian::date today = boost::posix_time::microsec_clock::universal_time().date();
   boost::gregorian::date maxKeepDate = today - boost::gregorian::months(numMonthsToKeep);

   for (const FilePath& auditFile : files)
   {
      // skip files that are not the same type as the one we just rotated
      if (!boost::starts_with(auditFile.getFilename(), fileName))
         continue;

      std::string auditFileName = auditFile.getFilename();

      // split the filename into dot-separated components
      std::vector<std::string> fileParts;
      boost::split(fileParts, auditFileName, boost::is_any_of("."));

      if (fileParts.size() < 4)
      {
         LOG_WARNING_MESSAGE("Encountered unknown/bad file " + auditFile.getAbsolutePath() +
                             " while attempting to remove stale files");
         continue;
      }

      // check to see if the newest (end) timestamp in the file is stale
      const std::string& timestamp = fileParts[2];
      boost::posix_time::ptime time;
      if (!date_time::parseUtcTimeFromFormatString(timestamp, "%Y-%m", &time))
      {
         LOG_WARNING_MESSAGE("Encountered unknown/bad file " + auditFile.getAbsolutePath() +
                             " while attempting to remove stale files - invalid timestamp " + timestamp);
         continue;
      }

      if (time.date() < maxKeepDate)
      {
         // file is stale - remove it
         error = auditFile.remove();
         if (error)
         {
            LOG_ERROR(error);
            LOG_ERROR_MESSAGE("Could not remove stale audit file " + auditFile.getAbsolutePath());
            continue;
         }
      }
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
   std::string logFileBasePath = options.rConsolePath.completeChildPath(logFile).getAbsolutePath();
   FilePath logFilePath(options.auditRConsoleCompress ? logFileBasePath + ".gz" : logFileBasePath);

   // if the log file is at its limit, see if we should rotate it
   if (isLogFileAtLimit(logFilePath, options.auditRConsoleUserLimitMb))
   {
      if (options.auditRConsoleUserLimitMonths > 0)
      {
         rotateLogFile(logFilePath,
                       ext,
                       true, // isConsoleLog
                       options.auditRConsoleCompress,
                       options.auditRConsoleUserLimitMonths);
      }
      else
      {
         return;
      }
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
      data = audit::consoleActionToJsonLogEntry(action).write();
   data += "\n";

   // append the data
   appendToLogFile(logFileBasePath, data, options.auditRConsoleCompress);

   // check for the limit and log a warning if we've reached it
   // and log rotation is disabled
   if (isLogFileAtLimit(logFilePath, options.auditRConsoleUserLimitMb) &&
       options.auditRConsoleUserLimitMonths <= 0)
   {
      boost::format fmt("R Console log file %1% has reached size limit of "
                        "%2% mb so no further console actions will be logged "
                        "for user %3% until the log file is removed/rotated.");
      std::string msg = boost::str(fmt % logFilePath.getAbsolutePath()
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
   FilePath logFilePath = options.rSessionsPath.completeChildPath(logFile);

   // if the log file is at its limit, see if we should rotate it
   if (isLogFileAtLimit(logFilePath, options.auditRSessionsLimitMb))
   {
      if (options.auditRSessionsLimitMonths > 0)
      {
         rotateLogFile(logFilePath,
                       ext,
                       false, // isConsoleLog
                       false, // no compression
                       options.auditRSessionsLimitMonths);
      }
      else
         return;
   }

   // if it's a csv then ensure it exists and has a header
   if (isCsv && !logFilePath.exists())
   {
       std::string header = "pid, username, timestamp, type, data\n";
       appendToLogFile(logFilePath.getAbsolutePath(), header, false);
   }

   // get data to append
   std::string data;
   if (isCsv)
      data = eventToCsv(event);
   else
      data = eventToJsonLogEntry(event).write();

   data += "\n";

   // append the data
   appendToLogFile(logFilePath.getAbsolutePath(), data, false);

   // check for the limit and log a warning if we've reached it
   // and log rotation is disabled
   if (isLogFileAtLimit(logFilePath, options.auditRSessionsLimitMb) &&
       options.auditRSessionsLimitMonths <= 0)
   {
      boost::format fmt("R sessions log file %1% has reached size limit of "
                        "%2% mb so no further session actions will be logged "
                        "until the log file is removed/rotated.");
      std::string msg = boost::str(fmt % logFilePath.getAbsolutePath()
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
   core::log::addLogDestination(server.logDestination());

   // collect system and rsession metrics once a minute
#ifndef __APPLE__
   server.addPeriodicWork(boost::bind(collectSystemMetrics, recordMultiMetric),
                          boost::posix_time::seconds(60),
                          false);
   if (rstudioSessionMetrics)
   {
      server.addPeriodicWork(boost::bind(
                                collectRSessionMetrics, boost::ref(server.ioService()),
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

