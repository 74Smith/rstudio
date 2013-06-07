/*
 * GraphiteService.cpp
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

#include <monitor/graphite/GraphiteService.hpp>

#include <boost/bind.hpp>
#include <boost/enable_shared_from_this.hpp>
#include <boost/foreach.hpp>

#include <boost/asio/write.hpp>
#include <boost/asio/placeholders.hpp>
#include <boost/asio/ip/host_name.hpp>
#include <boost/asio/ip/tcp.hpp>

#include <core/DateTime.hpp>

#include <core/http/TcpIpAsyncConnector.hpp>

#include <monitor/metrics/Metric.hpp>

// test with: netcat -k -l 2003

using namespace core;

namespace monitor {
namespace graphite {

namespace {

class GraphiteConnection :
   boost::noncopyable, public boost::enable_shared_from_this<GraphiteConnection>
{
public:
   GraphiteConnection(boost::asio::io_service& ioService)
      : ioService_(ioService), socket_(ioService)
   {
   }

   void writeMetrics(const std::string& address,
                     const std::string& port,
                     const std::string& metrics)
   {
      // store metrics for use after connection
      metrics_ = metrics;

      // connect to graphite
      boost::shared_ptr<http::TcpIpAsyncConnector> pConnector(
                     new http::TcpIpAsyncConnector(ioService_, &socket_));
      pConnector->connect(
                     address,
                     port,
                     boost::bind(&GraphiteConnection::handleConnection,
                                 GraphiteConnection::shared_from_this()),
                     boost::bind(&GraphiteConnection::handleConnectionError,
                                 GraphiteConnection::shared_from_this(), _1));
   }

private:
   void handleConnection()
   {
      // write metrics to graphite
      boost::asio::async_write(
                     socket_,
                     boost::asio::buffer(metrics_),
                     boost::bind(&GraphiteConnection::handleWrite,
                                 GraphiteConnection::shared_from_this(),
                                 boost::asio::placeholders::error));
   }

   void handleConnectionError(const Error& error)
   {
      LOG_ERROR(error);
   }

   void handleWrite(const boost::system::error_code& ec)
   {
      if (ec)
         LOG_ERROR(Error(ec, ERROR_LOCATION));
   }

private:
   boost::asio::io_service& ioService_;
   boost::asio::ip::tcp::socket socket_;
   std::string metrics_;
};

} // anonymous namespace

void GraphiteService::submitMetric(const metrics::Metric& metric)
{
   enqueMetric(metric);
}

void GraphiteService::submitMultiMetric(const metrics::MultiMetric& metric)
{
   BOOST_FOREACH(const metrics::MetricData& data, metric.data())
   {
      enqueMetric(metrics::Metric(metric.scope(),
                                  metric.intervalSeconds(),
                                  data,
                                  metric.type(),
                                  metric.unit(),
                                  metric.timestamp()));
   }
}

void GraphiteService::poll()
{
   writePendingMetrics();

   ioService_.poll();
   ioService_.reset();
}

void GraphiteService::enqueMetric(const metrics::Metric& metric)
{
   // format: <hostname>.<scope>.<name> <value> <timestamp>\n

   // convert timestamp to unix epoch
   double timestampSeconds = date_time::secondsSinceEpoch(metric.timestamp());

   // get hostname
   std::string hostname = boost::asio::ip::host_name();

   // format metric into graphite string and add it to pending metrics
   std::ostringstream os;
   os << hostname << "." << metric.scope() << "." << metric.data().name << " ";
   os << std::fixed << metric.data().value << " ";
   os << std::setprecision(0) << timestampSeconds << std::endl;
   pendingMetrics_ << os.str();
}

void GraphiteService::writePendingMetrics()
{
   // attempt to collect pending metrics
   std::string metrics = pendingMetrics_.str();
   pendingMetrics_.str("");

   // if there are pending metrics then kickoff a write
   if (!metrics.empty())
   {
      boost::shared_ptr<GraphiteConnection> pConnection(
                                       new GraphiteConnection(ioService_));
      pConnection->writeMetrics(address_, port_, metrics);
   }
}

} // namespace graphite
} // namespace monitor

