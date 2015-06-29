/*
 * GraphiteService.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef MONITOR_GRAPHITE_GRAPHITE_SERVICE_HPP
#define MONITOR_GRAPHITE_GRAPHITE_SERVICE_HPP

#include <string>
#include <sstream>

#include <boost/noncopyable.hpp>
#include <boost/asio/io_service.hpp>
#include <boost/asio/ip/host_name.hpp>

namespace rstudio {
namespace monitor {

namespace metrics {
   class Metric;
   class MultiMetric;
}

namespace graphite {

class GraphiteService : boost::noncopyable
{
public:
   GraphiteService(const std::string& address,
                   const std::string& port,
                   const std::string& clientId)
      : address_(address),
        port_(port),
        clientId_(clientId),
        hostname_(boost::asio::ip::host_name())
   {
   }

   void submitMetric(const metrics::Metric& metric);

   void submitMultiMetric(const metrics::MultiMetric& metric);

   void poll();

private:

   void enqueMetric(const metrics::Metric& metric);

   void writePendingMetrics();

private:
   std::string address_;
   std::string port_;
   std::string clientId_;
   std::string hostname_;
   boost::asio::io_service ioService_;
   std::ostringstream pendingMetrics_;
};

} // namespace graphite
} // namespace monitor
} // namespace rstudio

#endif // MONITOR_GRAPHITE_GRAPHITE_SERVICE_HPP

