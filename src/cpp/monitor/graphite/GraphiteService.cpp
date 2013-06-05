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

void GraphiteService::submitCommand(const Command& command)
{
   // initialize if not connected
   if (!connected_) {
      Error error = initialize();

      if (error) {
         LOG_ERROR(error);
         return;
      }
   }

   std::string data = serializeCommand(command);

   doWrite(data);
}

void GraphiteService::poll()
{
   ioService_.poll();
}

std::string GraphiteService::serializeCommand(const Command& command)
{
   // convert ts unix epoch
   double timestampSec = date_time::secondsSinceEpoch(command.ts);

   // convert command to string
   std::stringstream ss;
   ss << command.name << " " << command.value << " ";
   ss << std::fixed << std::setprecision(0) << timestampSec << "\n";
   return ss.str();
}

void GraphiteService::doWrite(const std::string& data) {

   shared_const_buffer buffer(data);

   // serialize command and start async write
   boost::asio::async_write(*pSocket_,
             buffer,
             boost::bind(&GraphiteService::handleWrite,
                         shared_from_this(),
                         boost::asio::placeholders::error));
}

void GraphiteService::handleWrite(const boost::system::error_code& ec)
{
   // check if there was an error
   if (ec)
   {
      handleError(ec);
   }
}

void GraphiteService::handleError(const boost::system::error_code& ec)
{
   // Log Error
   LOG_ERROR(Error(ec, ERROR_LOCATION));

   Error error = core::http::closeSocket(*pSocket_);
   if (error) {
      LOG_ERROR(error);
   }

   // reset socket
   pSocket_.reset(new boost::asio::ip::tcp::socket(ioService_));

   connected_ = false;
}

} // namespace graphite
} // namespace monitor

