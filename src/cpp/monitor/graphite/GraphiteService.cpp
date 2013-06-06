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

#include <boost/function.hpp>
#include <boost/bind.hpp>
#include <boost/asio/write.hpp>
#include <boost/asio/io_service.hpp>
#include <boost/asio/placeholders.hpp>
#include <boost/asio/ip/host_name.hpp>

#include <core/Log.hpp>
#include <core/Error.hpp>
#include <core/DateTime.hpp>

#include <core/http/SocketUtils.hpp>
#include <core/http/TcpIpSocketUtils.hpp>

using namespace core;

namespace monitor {
namespace graphite {

namespace {

} // anonymous namespace
   

Error GraphiteService::initialize()
{
   // connect to socket synchronously
   Error error = core::http::connect(ioService_,
                              address_,
                              port_,
                              pSocket_.get());

   if (!error) {
      connected_ = true;
   }

   return error;
}

void GraphiteService::submitMetric(const Metric& metric)
{
   // initialize if not connected
   if (!connected_)
   {
      Error error = initialize();
      if (error)
      {
         LOG_ERROR(error);
         return;
      }
   }

   // serialize command
   std::string data = serializeMetric(metric);

   // write command
   doWrite(data);
}

void GraphiteService::poll()
{
   ioService_.poll();
}

void GraphiteService::close()
{
   connected_ = false;

   // shutdown and close socket
   Error error = core::http::closeSocket(*pSocket_);
   if (error) {
      LOG_ERROR(error);
   }

   // reset socket
   pSocket_.reset(new boost::asio::ip::tcp::socket(ioService_));
}

void GraphiteService::doWrite(const std::string& data)
{

   // create SharedBuffer from data
   SharedConstBuffer buffer(data);

   // start async write
   boost::asio::async_write(*pSocket_,
             buffer,
             boost::bind(&GraphiteService::handleWrite,
                         this,
                         boost::asio::placeholders::error));
}

void GraphiteService::handleWrite(const boost::system::error_code& ec)
{
   // check if there was an error
   if (ec)
   {
      handleError(Error(ec, ERROR_LOCATION));
   }
}

void GraphiteService::handleError(Error error)
{
   // log error
   LOG_ERROR(error);

   // close socket
   close();
}

std::string GraphiteService::serializeMetric(const Metric& metric)
{
   // format: <hostname>.<scope>.<name> <value> <timestamp>\n

   // convert timestamp to unix epoch
   double timestampSeconds = date_time::secondsSinceEpoch(metric.timestamp());

   // get hostname
   std::string hostname = boost::asio::ip::host_name();

   // format metric into graphite string
   std::stringstream ss;
   ss << hostname << "." << metric.scope() << "." << metric.name() << " ";
   ss << std::fixed << metric.value() << " ";
   ss << std::fixed << std::setprecision(0) << timestampSeconds << std::endl;

   return ss.str();
}


} // namespace graphite
} // namespace monitor

