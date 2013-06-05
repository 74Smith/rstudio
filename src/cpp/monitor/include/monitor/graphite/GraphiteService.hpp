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

#ifndef MONITOR_GRAPHITE_GRAPHITE_HPP
#define MONITOR_GRAPHITE_GRAPHITE_HPP

#include <vector>

#include <boost/noncopyable.hpp>
#include <boost/scoped_ptr.hpp>
#include <boost/asio/buffer.hpp>
#include <boost/asio/io_service.hpp>
#include <boost/asio/ip/tcp.hpp>

#include <boost/date_time/posix_time/ptime.hpp>

#include <monitor/metrics/Metric.hpp>

namespace monitor {
namespace graphite {

struct Command
{
   Command()
      : value(0), ts(boost::date_time::not_a_date_time)
   {
   }

   Command(const std::string& name, double value, boost::posix_time::ptime ts)
      : name(name), value(value), ts(ts)
   {
   }

   std::string name;
   double value;
   boost::posix_time::ptime ts;
};

class GraphiteService : boost::noncopyable
{

public:
   GraphiteService(const std::string& address, const std::string& port)
      : connected_(false),
        address_(address),
        port_(port),
        pSocket_(new boost::asio::ip::tcp::socket(ioService_))
   {
   }

   core::Error initialize();

   void submitCommand(const Command& command);

   void poll();

protected:
   void handleWrite(const boost::system::error_code& ec);

   void handleError(const boost::system::error_code& ec);

private:
   std::string serializeCommand(const Command& command);

   bool connected_;
   std::string address_;
   std::string port_;
   boost::asio::io_service ioService_;
   boost::scoped_ptr<boost::asio::ip::tcp::socket> pSocket_;
};


} // namespace graphite
} // namespace monitor

#endif // MONITOR_GRAPHITE_GRAPHITE_HPP

