/*
 * GraphiteService.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <monitor/graphite/GraphiteService.hpp>

#include <boost/bind/bind.hpp>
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

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace monitor {
namespace graphite {

namespace {

class GraphiteConnection :
   boost::noncopyable, public boost::enable_shared_from_this<GraphiteConnection>
{
public:
   GraphiteConnection(boost::asio::io_context& ioContext)
      : ioContext_(ioContext), socket_(ioContext)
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
                     new http::TcpIpAsyncConnector(ioContext_, &socket_));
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
   boost::asio::io_context& ioContext_;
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
                                  data,
                                  metric.type(),
                                  metric.unit(),
                                  metric.timestamp()));
   }
}

void GraphiteService::poll()
{
   writePendingMetrics();

   ioContext_.poll();
   ioContext_.restart();
}

void GraphiteService::enqueMetric(const metrics::Metric& metric)
{
   // format: <clientid>.<hostname>.<scope>.<name> <value> <timestamp>\n

   // convert timestamp to unix epoch
   double timestampSeconds = date_time::secondsSinceEpoch(metric.timestamp());

   // format metric into graphite string and add it to pending metrics
   std::ostringstream os;
   if (!clientId_.empty())
      os << clientId_ << ".";
   os << hostname_ << "." << metric.scope() << "." << metric.data().name << " ";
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
                                       new GraphiteConnection(ioContext_));
      pConnection->writeMetrics(address_, port_, metrics);
   }
}

} // namespace graphite
} // namespace monitor
} // namespace rstudio

