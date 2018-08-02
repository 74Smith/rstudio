/*
 * ConnectionContext.cpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#include <server_core/http/ConnectionContext.hpp>

#include <boost/asio/placeholders.hpp>

namespace rstudio {
namespace server_core {
namespace http {
namespace {

bool isFinalChunk(const std::string& chunk)
{
   return chunk == "0\r\n\r\n";
}

} // anonymous namespace

using namespace rstudio::core;
using namespace rstudio::core::http;

ConnectionContext::ConnectionContext(const boost::shared_ptr<core::http::AsyncConnection>& connection,
                                     const std::string& user, uint64_t id,
                                     std::atomic<unsigned int>& connectionCount) :
   connection_(connection), user_(user), id_(id), connectionCount_(connectionCount), closed_(false),
   writeState_(WriteState::Initial)
{
  // increment connection counter
  connectionCount_.fetch_add(1);
}

ConnectionContext::~ConnectionContext()
{
  // decrement connection counter
  connectionCount_.fetch_sub(1);
}

void ConnectionContext::setConnectionClosedCallback(boost::function<void(void)> onClose)
{
   onClose_ = onClose;

   // attempt to read from the socket
   // at this point the client should not be transferring anymore data,
   // but we'll just keep reading (and discarding) the data until we get conn close errors
   boost::asio::mutable_buffers_1 buffer(readBuff_, 1);
   connection_->asyncReadSome(buffer, boost::bind(&ConnectionContext::onRead,
                                                  shared_from_this(), _1, _2));
}

void ConnectionContext::onRead(const boost::system::error_code& ec, size_t read)
{
   if (!ec)
   {
      // keep reading until there is a problem
      boost::asio::mutable_buffers_1 buffer(readBuff_, 1);
      connection_->asyncReadSome(buffer, boost::bind(&ConnectionContext::onRead,
                                                     shared_from_this(), _1, _2));
      return;
   }

   closed_ = true;

   // we assume all read errors mean the socket is closed
   // invoke the close handler
   if (onClose_)
   {
      onClose_();
      onClose_ = boost::function<void(void)>();

      // destruct the functor to release any bound variables as they are no longer necessary
      onClose_.clear();
   }
}

void ConnectionContext::writeStreamResponse(const json::Value& json, int statusCode,
                                           const std::string& contentType)
{
   writeStreamResponseImpl(json::write(json) + "\n", statusCode, contentType);
}

void ConnectionContext::writeStreamResponse(const std::string& output, int statusCode,
                                            const std::string& contentType)
{
   writeStreamResponseImpl(output, statusCode, contentType);
}

void ConnectionContext::endStream()
{
   writeStreamResponseImpl(std::string());
}

void ConnectionContext::writeStreamResponseImpl(const std::string& rawData, int statusCode,
                                                const std::string& contentType)
{
   bool beginWriting = false;

   boost::unique_lock<boost::mutex> lock(mutex_);

   if (closed_) return;

   if (writeState_ == WriteState::Initial)
   {
      Response& response = connection_->response();
      response.setNoCacheHeaders();
      if (response.contentType().empty())
          response.setContentType(contentType) ;

      // set chunked encoding
      response.setHeader(kTransferEncoding, kChunkedTransferEncoding);

      response.setStatusCode(statusCode);
      connection_->writeResponseHeaders(boost::bind(&ConnectionContext::onWrite,
                                                    shared_from_this(),
                                                    boost::asio::placeholders::error));

      writeState_ = WriteState::SendingHeaders;
   }

   // only begin writing if we have already sent the headers and we
   // are not in the middle of sending them - we must not interleave
   // writes, or data could be sent incorrectly
   beginWriting = writeBuffer_.empty() && writeState_ == WriteState::HeadersSent;
   writeBuffer_.push(http::util::formatMessageAsHttpChunk(rawData));

   if (beginWriting)
      writeNext(lock);
}

void ConnectionContext::onWrite(const boost::system::error_code& ec)
{
   boost::unique_lock<boost::mutex> lock(mutex_);

   if (ec)
   {
      // could not write - something is wrong with the connection - close it
      connection_->close();
      return;
   }

   if (closed_) return;

   if (writeState_ == WriteState::SendingHeaders)
      writeState_ = WriteState::HeadersSent;
   else
   {
      // free the message that was just written
      // we do this here because the message has to exist in memory
      // for the entire duration of the asynchronous write
      writeBuffer_.pop();
   }

   if (writeState_ == WriteState::SendingLastChunk)
   {
      writeState_ = WriteState::LastChunkSent;
      connection_->close();
      return;
   }

   writeNext(lock);
}

void ConnectionContext::writeNext(const boost::unique_lock<boost::mutex>& lock)
{
   // requires prior synchronization
   BOOST_ASSERT(lock.owns_lock());

   if (closed_ || writeBuffer_.empty()) return;

   const std::string& dataStr = writeBuffer_.front();
   if (isFinalChunk(dataStr))
      writeState_ = WriteState::SendingLastChunk;

   std::vector<boost::asio::const_buffer> buffers;
   buffers.emplace_back(dataStr.c_str(), dataStr.size());

   connection_->asyncWrite(buffers,
                           boost::bind(&ConnectionContext::onWrite,
                                       shared_from_this(),
                                       boost::asio::placeholders::error));
}

} // namespace http
} // namespace server_core
} // namespace rstudio

