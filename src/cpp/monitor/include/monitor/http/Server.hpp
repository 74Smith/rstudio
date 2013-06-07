/*
 * Server.hpp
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

#ifndef MONITOR_HTTP_SERVER_HPP
#define MONITOR_HTTP_SERVER_HPP

#include <boost/utility.hpp>
#include <boost/function.hpp>

#include <core/FilePath.hpp>

#include <core/http/LocalStreamAsyncServer.hpp>

#include <monitor/metrics/Metric.hpp>

namespace core {
   class Error;
   namespace http {
      class Request;
      class Response;
   }
}

namespace monitor {

namespace http {

class Server : boost::noncopyable
{
public:
   Server(const std::string& name,
          const core::FilePath& localStreamPath,
          const std::string& sharedSecret,
          metrics::MetricHandler metricHandler,
          metrics::MultiMetricHandler multiMetricHandler)
      : httpServer_(name,
                    std::string(),
                    core::system::EveryoneReadWriteMode),
        localStreamPath_(localStreamPath),
        sharedSecret_(sharedSecret),
        metricHandler_(metricHandler),
        multiMetricHandler_(multiMetricHandler)
   {
      httpServer_.setScheduledCommandInterval(
                        boost::posix_time::milliseconds(250));
   }

public:
   // add some work to perform periodically
   void addPeriodicWork(const boost::function<void()>& work,
                        boost::posix_time::time_duration interval);

   // run the server (doesn't return)
   core::Error run();

private:
   void logMetricsHandler(const core::http::Request& request,
                          core::http::Response* pResponse);

   void logMultiMetricsHandler(const core::http::Request& request,
                               core::http::Response* pResponse);

   bool verifySharedSecret(const core::http::Request& request);

private:
   core::http::LocalStreamAsyncServer httpServer_;
   const core::FilePath localStreamPath_;
   std::string sharedSecret_;
   metrics::MetricHandler metricHandler_;
   metrics::MultiMetricHandler multiMetricHandler_;
};


} // namespace http
} // namespace monitor

#endif // MONITOR_HTTP_SERVER_HPP

