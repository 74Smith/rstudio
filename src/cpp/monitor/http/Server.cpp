/*
 * Server.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <monitor/http/Server.hpp>

#include <boost/foreach.hpp>

#include <core/Log.hpp>
#include <core/PeriodicCommand.hpp>

#include <core/http/HeaderCookieConstantsOverlay.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/system/PosixUser.hpp>

#include <monitor/MonitorConstants.hpp>
#include <monitor/events/EventUtils.hpp>
#include <monitor/metrics/Metric.hpp>
#include <monitor/metrics/ProcessInfo.hpp>
#include <monitor/rrd/RRDExport.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FileLogDestination.hpp>

#include "Constants.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace monitor {
namespace http {

namespace {

bool executeWork(boost::function<void()> work)
{
   work();
   return true;
}

void setResponse(const Error& error, core::http::Response* pResponse)
{
   if (error.getCode() == json::errc::ParseError ||
       error.getCode() == json::errc::ParamMissing ||
       error.getCode() == json::errc::ParamTypeMismatch)
   {
      pResponse->setError(core::http::status::BadRequest,
                          "Missing or invalid JSON parameter");
   }
   else
   {
      pResponse->setError(error);
   }
}

template <typename T>
Error parseMetrics(const std::string& body, T* pMetrics)
{
   // parse the json
   json::Value bodyJson;
   if (bodyJson.parse(body))
      return Error(json::errc::ParseError, ERROR_LOCATION);


   // check for a single value or an array of values
   if (json::isType<json::Array>(bodyJson))
   {
      const json::Array& metricsJson = bodyJson.getArray();
      for (const json::Value& metricJson : metricsJson)
      {
         if (!json::isType<json::Object>(metricJson))
            return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

         typename T::value_type metric;
         Error error = metrics::metricFromJson(metricJson.getObject(), &metric);
         if (error)
            return error;

         pMetrics->push_back(metric);
      }
   }
   else if (json::isType<json::Object>(bodyJson))
   {
      typename T::value_type metric;
      Error error = metrics::metricFromJson(bodyJson.getObject(), &metric);
      if (error)
         return error;

      pMetrics->push_back(metric);
   }
   else
   {
      return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);
   }

   return Success();
}

class MonitorLogDestination : public log::FileLogDestination
{
public:
   explicit MonitorLogDestination(const FilePath& logDirectory) :
      log::FileLogDestination(
         core::system::generateShortenedUuid(),
         log::LogLevel::WARN,
         log::LogMessageFormatType::PRETTY,
         kMonitorLogFileStem,
         log::FileLogOptions(logDirectory, false),
         false)
   {
   }
};

Error parseEvent(const std::string& body, Event* pEvent)
{
   // parse the json
   json::Value bodyJson;
   if (bodyJson.parse(body))
      return Error(json::errc::ParseError, ERROR_LOCATION);

   // ensure it's an object
   if (json::isType<json::Object>(bodyJson))
   {
      return eventFromJson(bodyJson.getObject(), pEvent);
   }
   else
   {
      return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);
   }
}

Error parseConsoleAction(const std::string& body, audit::ConsoleAction* pAction)
{
   // parse the json
   json::Value bodyJson;
   if (bodyJson.parse(body))
      return Error(json::errc::ParseError, ERROR_LOCATION);

   // ensure it's an object
   if (json::isType<json::Object>(bodyJson))
   {
      *pAction = audit::consoleActionFromJson(bodyJson.getObject());
      return Success();
   }
   else
   {
      return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);
   }
}

} // anonymous namespace
   
Server::Server(const std::string& name,
               const core::FilePath& localStreamPath,
               const std::string& sharedSecret,
               metrics::MetricHandler metricHandler,
               metrics::MultiMetricHandler multiMetricHandler,
               const core::FilePath& logDirectory,
               boost::function<void(const Event&)> eventHandler,
               boost::function<void(const audit::ConsoleAction&)> consoleHandler,
               const core::FilePath& rrdtoolPath,
               const core::FilePath& rrdDataPath)
   : httpServer_(name,
                 std::string(),
                 core::FileMode::ALL_READ_WRITE),
     localStreamPath_(localStreamPath),
     sharedSecret_(sharedSecret),
     metricHandler_(metricHandler),
     multiMetricHandler_(multiMetricHandler),
     pLogDestination_(new MonitorLogDestination(logDirectory)),
     eventHandler_(eventHandler),
     consoleHandler_(consoleHandler),
     rrdGraph_(rrdtoolPath.getAbsolutePath(),
               rrdDataPath.getAbsolutePath(),
               &processSupervisor_)
{
   // scheduler should look for work every 50ms
   boost::posix_time::milliseconds interval(50);
   httpServer_.setScheduledCommandInterval(interval);

   // connect process supervisor to scheduler
   addPeriodicWork(boost::bind(&Server::pollProcessSupervisor, this), interval);
}


// add some work to perform periodically
void Server::addPeriodicWork(const boost::function<void()>& work,
                             boost::posix_time::time_duration interval,
                             bool immediate)
{
   boost::shared_ptr<ScheduledCommand>
      pCommand(new PeriodicCommand(interval,
                                   boost::bind(executeWork, work),
                                   immediate));
   httpServer_.addScheduledCommand(pCommand);
}

// run the server
Error Server::run()
{
   // initialize the local stream
   Error error = httpServer_.init(localStreamPath_);
   if (error)
      return error;

   // add handlers

   httpServer_.addBlockingHandler(kMonitorLogMetrics,
     secureHandler(boost::bind(&Server::logMetricsHandler, this, _1, _2)));

   httpServer_.addBlockingHandler(kMonitorLogMultiMetrics,
     secureHandler(boost::bind(&Server::logMultiMetricsHandler, this, _1, _2)));

   httpServer_.addBlockingHandler(kMonitorLog,
     secureHandler(boost::bind(&Server::logHandler, this, _1, _2)));

   httpServer_.addBlockingHandler(kMonitorLogEvent,
     secureHandler(boost::bind(&Server::logEventHandler, this, _1, _2)));

   httpServer_.addBlockingHandler(kMonitorLogConsoleAction,
     secureHandler(boost::bind(&Server::logConsoleActionHandler, this, _1, _2)));

   httpServer_.addBlockingHandler("/get_process_info",
     secureHandler(boost::bind(&Server::getProcessInfo, this, _1, _2)));

   httpServer_.addHandler("/rrd_export_flot",
                          boost::bind(monitor::rrd::handleRrdFlotRequest,
                                      &rrdGraph_, _1));

   // run the server
   return httpServer_.runSingleThreaded();
}


core::http::UriHandlerFunction Server::secureHandler(
                                 core::http::UriHandlerFunction coreHandler)
{
   return boost::bind(&Server::callSecureHandler, this, coreHandler, _1, _2);
}

void Server::callSecureHandler(core::http::UriHandlerFunction handler,
                               const core::http::Request& request,
                               core::http::Response* pResponse)
{
   // verify we have the shared secret
   std::string sharedSecret = request.headerValue(kMonitorSharedSecretHeader);
   if (sharedSecret_.empty() || (sharedSecret == sharedSecret_))
   {
      handler(request, pResponse);
   }
   else
   {
       pResponse->setStatusCode(core::http::status::Unauthorized);
   }
}

void Server::logHandler(const core::http::Request& request,
                        core::http::Response* pResponse)
{
   // parse the log entry out of the request body
   json::Value bodyJson;
   if (bodyJson.parse(request.body()))
   {
      setResponse(Error(json::errc::ParseError, ERROR_LOCATION),
                  pResponse);
   }
   else if (json::isType<json::Object>(bodyJson))
   {
      std::string programIdentity;
      int level;
      std::string message;
      Error error = json::readObject(bodyJson.getObject(),
                              kMonitorLogProgramIdentity, programIdentity,
                              kMonitorLogLevel, level,
                              kMonitorLogMessage, message);
      if (error)
      {
         setResponse(error, pResponse);
      }
      else
      {
         // escape newlines to ensure monitor/admin log viewing services can properly handle the message
         boost::algorithm::replace_all(message, "\n", "|||");

         switch ((log::LogLevel)level)
         {
            case log::LogLevel::DEBUG:
            {
               log::logDebugMessage(message);
               break;
            }
            case log::LogLevel::INFO:
            {
               log::logInfoMessage(message);
               break;
            }
            case log::LogLevel::WARN:
            {
               log::logWarningMessage(message);
               break;
            }
            case log::LogLevel::ERR:
            {
               log::logErrorMessage(message);
               break;
            }
            case log::LogLevel::OFF:
               break;
            default:
            {
               log::logErrorMessage(
                  "Invalid log level (" +
                     safe_convert::numberToString(level) +
                     ") supplied for message \"" +
                     message +
                     "\"",
                  ERROR_LOCATION);
            }
         }

         pResponse->setStatusCode(core::http::status::Ok);
      }
   }
   else
   {
      setResponse(Error(json::errc::ParamTypeMismatch, ERROR_LOCATION),
                  pResponse);
   }

}

void Server::logMetricsHandler(const core::http::Request& request,
                              core::http::Response* pResponse)
{
   // read metrics
   std::vector<metrics::Metric> metrics;
   Error error = parseMetrics(request.body(), &metrics);
   if (error)
   {
      setResponse(error, pResponse);
      return;
   }

   // pass them off to the metric handler
   std::for_each(metrics.begin(), metrics.end(), metricHandler_);

   // return success
   pResponse->setStatusCode(core::http::status::Ok);
}

void Server::logMultiMetricsHandler(const core::http::Request& request,
                                    core::http::Response* pResponse)
{
   // read metrics
   std::vector<metrics::MultiMetric> metrics;
   Error error = parseMetrics(request.body(), &metrics);
   if (error)
   {
      setResponse(error, pResponse);
      return;
   }

   // pass them off to the multi metric handler
   std::for_each(metrics.begin(), metrics.end(), multiMetricHandler_);

   // return success
   pResponse->setStatusCode(core::http::status::Ok);
}

void Server::logEventHandler(const core::http::Request& request,
                             core::http::Response* pResponse)
{
   // parse the event
   Event event;
   Error error = parseEvent(request.body(), &event);
   if (error)
   {
      setResponse(error, pResponse);
      return;
   }

   // forward to underlying handler
   eventHandler_(event);

   // return success
   pResponse->setStatusCode(core::http::status::Ok);
}

void Server::logConsoleActionHandler(const core::http::Request& request,
                                     core::http::Response* pResponse)
{
   // parse the console action
   audit::ConsoleAction action;
   Error error = parseConsoleAction(request.body(), &action);
   if (error)
   {
      setResponse(error, pResponse);
      return;
   }

   // forward to underlying handler
   consoleHandler_(action);

   // return success
   pResponse->setStatusCode(core::http::status::Ok);
}

void Server::getProcessInfo(const core::http::Request& request,
                            core::http::Response* pResponse)
{
   // parse arry of pids out of request body
   json::Value bodyJson;
   if (bodyJson.parse(request.body()))
   {
      setResponse(Error(json::errc::ParseError, ERROR_LOCATION), pResponse);
   }
   else if (!json::isType<json::Array>(bodyJson))
   {
      setResponse(Error(json::errc::ParamTypeMismatch, ERROR_LOCATION),
                  pResponse);

   }
   else
   {
      // get pids
      const json::Array& pidsJson = bodyJson.getArray();
      std::vector<PidType> pids;
      for (const json::Value& pidValue : pidsJson)
      {
         if (json::isType<int>(pidValue))
            pids.push_back(pidValue.getInt());
      }

      // get process info for pids
      std::vector<metrics::ProcessInfo> processes = metrics::getProcesses(pids);

      // build json array to return
      json::Array processesJson;
      BOOST_FOREACH(const metrics::ProcessInfo& process, processes)
      {
         json::Object processJson;

         // pid
         processJson["pid"] = process.pid();

         // creation time
         boost::posix_time::ptime creationTime;
         Error error = process.creationTime(&creationTime);
         if (error)
         {
            LOG_ERROR(error);
            continue;
         }
         processJson["creation_time"] = date_time::millisecondsSinceEpoch(
                                                                  creationTime);

         // username
         std::string username;
         error = process.username(&username);
         if (error)
         {
            LOG_ERROR(error);
            continue;
         }
         processJson["username"] = username;

         // cpu times
         metrics::CpuTimes cpuTimes;
         error = process.cpuTimes(&cpuTimes);
         if (error)
         {
            LOG_ERROR(error);
            continue;
         }
         processJson["cpu"] = cpuTimes.system + cpuTimes.user;

         // memory info
         metrics::MemoryInfo memoryInfo;
         error = process.memoryInfo(&memoryInfo);
         if (error)
         {
            LOG_ERROR(error);
            continue;
         }
         processJson["rss"] = memoryInfo.rss;

         // memory percent
         double memoryPercent;
         error = process.memoryPercent(&memoryPercent);
         if (error)
         {
            LOG_ERROR(error);
            continue;
         }
         processJson["memory_percent"] = memoryPercent;

         // add the process to the array
         processesJson.push_back(processJson);
      }

      // write json into body
      pResponse->setStatusCode(core::http::status::Ok);
      pResponse->setNoCacheHeaders();
      pResponse->setContentType("application/json");
      pResponse->setBody(processesJson.writeFormatted());
   }
}


void Server::pollProcessSupervisor()
{
   processSupervisor_.poll();
}


} // namespace http
} // namespace monitor
} // namespace rstudio

