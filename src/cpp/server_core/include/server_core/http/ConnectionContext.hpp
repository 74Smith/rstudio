/*
 * ConnectionContext.hpp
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


#ifndef SERVER_CORE_CONNECTION_CONTEXT
#define SERVER_CORE_CONNECTION_CONTEXT

#include <boost/enable_shared_from_this.hpp>

#include <atomic>
#include <queue>

#include <boost/enable_shared_from_this.hpp>
#include <boost/thread/mutex.hpp>

#include <core/http/Response.hpp>
#include <core/http/AsyncUriHandler.hpp>
#include <core/json/JsonRpc.hpp>

namespace rstudio {
namespace server_core {
namespace http {

// connection context which stores information about the connection in addition
// to the connetion pointer itself. used for invocation of all rest uris
class ConnectionContext : public boost::enable_shared_from_this<ConnectionContext>
{
public:
   ConnectionContext(const boost::shared_ptr<core::http::AsyncConnection>& connection,
                     const std::string& user, uint64_t id, std::atomic<unsigned int>& connectionCount);

   ~ConnectionContext();

   boost::shared_ptr<core::http::AsyncConnection> connection() const { return connection_; }
   const std::string& user() const { return user_; }
   uint64_t id() const { return id_; }

   void setConnectionClosedCallback(boost::function<void(void)> onClose);

   void writeStreamResponse(const core::json::Value& response, int statusCode,
                            const std::string& contentType = "application/json");

   void writeStreamResponse(const std::string& output, int statusCode,
                            const std::string& contentType = "text/plain");

   void endStream();

private:
   enum class WriteState
   {
      Initial = 0,
      SendingHeaders = 1,
      HeadersSent = 2,
      SendingLastChunk = 3,
      LastChunkSent = 4
   };

   boost::shared_ptr<core::http::AsyncConnection> connection_;
   std::string user_;
   uint64_t id_;
   std::atomic<unsigned int>& connectionCount_;
   std::atomic<bool> closed_;
   WriteState writeState_;
   boost::function<void(void)> onClose_;
   char readBuff_[1];

   // write synchronoization
   // necessary for streaming writes
   boost::mutex mutex_;
   std::queue<std::string> writeBuffer_;

   void onRead(const boost::system::error_code& ec, size_t read);
   void onWrite(const boost::system::error_code& ec);
   void writeNext(const boost::unique_lock<boost::mutex>& lock);

   void writeStreamResponseImpl(const std::string& rawData, int statusCode = core::http::status::Ok,
                                const std::string& contentType = "");
};

} // namespace http
} // namespace server_core
} // namespace rstudio

#endif
