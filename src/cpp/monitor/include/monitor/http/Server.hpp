/*
 * Server.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_HTTP_SERVER_HPP
#define MONITOR_HTTP_SERVER_HPP

#include <boost/utility.hpp>
#include <boost/function.hpp>

#include <shared_core/FilePath.hpp>
#include <shared_core/ILogDestination.hpp>

#include <core/http/LocalStreamAsyncServer.hpp>

#include <monitor/audit/ConsoleAction.hpp>
#include <monitor/events/Event.hpp>
#include <monitor/metrics/Metric.hpp>
#include <monitor/rrd/RRDGraph.hpp>

namespace rstudio {
namespace core {
   class Error;
   namespace http {
      class Request;
      class Response;
   }
}
}

namespace rstudio {
namespace monitor {

namespace http {

class Server : boost::noncopyable
{
public:
   Server(const std::string& name,
          const core::FilePath& localStreamPath,
          const std::string& sharedSecret,
          metrics::MetricHandler metricHandler,
          metrics::MultiMetricHandler multiMetricHandler,
          const core::FilePath& logDirectory,
          boost::function<void(const Event&)> eventHandler,
          boost::function<void(const audit::ConsoleAction&)> consoleHandler,
          const core::FilePath& rrdtoolPath,
          const core::FilePath& rrdDataPath);

public:
   // add some work to perform periodically
   void addPeriodicWork(const boost::function<void()>& work,
                        boost::posix_time::time_duration interval,
                        bool immediate = true);

   // get access to the server's log destination (so it can be registered
   // as a global log handler if desired)
   std::shared_ptr<core::log::ILogDestination> logDestination() { return pLogDestination_; }

   // run the server (doesn't return)
   core::Error run();

   boost::asio::io_service& ioService() { return httpServer_.ioService(); }

private:

   core::http::UriHandlerFunction secureHandler(
                              core::http::UriHandlerFunction coreHandler);

   void callSecureHandler(core::http::UriHandlerFunction handler,
                          const core::http::Request& request,
                          core::http::Response* pResponse);

   void logHandler(const core::http::Request& request,
                   core::http::Response* pResponse);

   void logMetricsHandler(const core::http::Request& request,
                          core::http::Response* pResponse);

   void logMultiMetricsHandler(const core::http::Request& request,
                               core::http::Response* pResponse);

   void logEventHandler(const core::http::Request& request,
                        core::http::Response* pResponse);

   void logConsoleActionHandler(const core::http::Request& request,
                                core::http::Response* pResponse);

   void getProcessInfo(const core::http::Request& request,
                       core::http::Response* pResponse);

   void pollProcessSupervisor();

private:
   core::http::LocalStreamAsyncServer httpServer_;
   const core::FilePath localStreamPath_;
   std::string sharedSecret_;
   metrics::MetricHandler metricHandler_;
   metrics::MultiMetricHandler multiMetricHandler_;
   std::shared_ptr<core::log::ILogDestination> pLogDestination_;
   boost::function<void(const Event&)> eventHandler_;
   boost::function<void(const audit::ConsoleAction&)> consoleHandler_;
   core::system::ProcessSupervisor processSupervisor_;
   monitor::rrd::RRDGraph rrdGraph_;
};


} // namespace http
} // namespace monitor
} // namespace rstudio

#endif // MONITOR_HTTP_SERVER_HPP

