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
#include <boost/enable_shared_from_this.hpp>
#include <boost/date_time/posix_time/ptime.hpp>

#include <core/Error.hpp>

#include <monitor/metrics/Metric.hpp>

using namespace core;


namespace monitor {

using namespace metrics;

namespace graphite {

class GraphiteService : boost::noncopyable
{

   // A reference-counted non-modifiable buffer class
   class SharedConstBuffer
   {
   public:
      explicit SharedConstBuffer(const std::string& data)
       : data_(new std::vector<char>(data.begin(), data.end())),
         buffer_(boost::asio::buffer(*data_))
      {
      }

      // Implement the ConstBufferSequence requirements
      typedef boost::asio::const_buffer value_type;
      typedef const boost::asio::const_buffer* const_iterator;
      const boost::asio::const_buffer* begin() const
      {
         return &buffer_;
      }
      const boost::asio::const_buffer* end() const {
         return &buffer_ + 1;
      }

   private:
      boost::shared_ptr<std::vector<char> > data_;
      boost::asio::const_buffer buffer_;
   };

public:
   GraphiteService(const std::string& address, const std::string& port)
      : connected_(false),
        address_(address),
        port_(port),
        pSocket_(new boost::asio::ip::tcp::socket(ioService_))
   {
   }

   core::Error initialize();

   void submitMetric(const metrics::Metric& metric);

   void submitCommand(const Command& command);

   void poll();

   void close();

protected:
   void doWrite(const std::string& data);

   void handleWrite(const boost::system::error_code& ec);

   void handleError(Error error);

private:
   std::string serializeMetric(const Metric& metric);

   bool connected_;
   std::string address_;
   std::string port_;
   boost::asio::io_service ioService_;
   boost::scoped_ptr<boost::asio::ip::tcp::socket> pSocket_;
};

} // namespace graphite
} // namespace monitor

#endif // MONITOR_GRAPHITE_GRAPHITE_HPP

