/*
 * GraphiteService.hpp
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

#ifndef MONITOR_GRAPHITE_GRAPHITE_SERVICE_HPP
#define MONITOR_GRAPHITE_GRAPHITE_SERVICE_HPP

#include <string>
#include <sstream>

#include <boost/noncopyable.hpp>
#include <boost/asio/io_service.hpp>

namespace monitor {

namespace metrics {
   class Metric;
   class MultiMetric;
}

namespace graphite {

class GraphiteService : boost::noncopyable
{
public:
   GraphiteService(const std::string& address, const std::string& port)
      : address_(address),
        port_(port)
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
   boost::asio::io_service ioService_;
   std::ostringstream pendingMetrics_;
};

} // namespace graphite
} // namespace monitor

#endif // MONITOR_GRAPHITE_GRAPHITE_SERVICE_HPP

