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

#include <boost/asio/write.hpp>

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
   return Success();

   /*
   return core::http::connect(ioService_,
                              address_,
                              port_,
                              pSocket_.get());
   */
}

void GraphiteService::submitCommand(const Command& command)
{
   // to extract the timestamp in milliseconds or seconds
   /*
   double timestampMs = date_time::millisecondsSinceEpoch(command.ts());
   double timestampSec = date_time::secondsSinceEpoch(command.ts());
   */

   // some variation of boost::asio::async_write should be used here


   // on error
   /*
   Error error = core::http::closeSocket(*pSocket_);
   if (error)
      LOG_ERROR(error);
   pSocket_.reset(new boost::asio::ip::tcp::socket(ioService_));
   */


}

void GraphiteService::poll()
{
   ioService_.poll();
}


} // namespace graphite
} // namespace monitor

