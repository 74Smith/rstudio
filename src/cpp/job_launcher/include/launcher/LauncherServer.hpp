/*
 * LauncherServer.hpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#ifndef LAUNCHER_SERVER_HPP
#define LAUNCHER_SERVER_HPP

#include <atomic>

#include <boost/asio/signal_set.hpp>

#include <core/http/AsyncConnection.hpp>
#include <core/http/AsyncUriHandler.hpp>
#include <core/http/AsyncServer.hpp>

#include <launcher/ConfigConstants.hpp>
#include <launcher/Routing.hpp>

namespace rstudio {

namespace core {
   class Error;
}

namespace job_launcher {

// singleton
class Server;
Server& server();

// server
class Server : boost::noncopyable
{
public:
   Server(const std::string& unixSocketFilePath,
          bool authEnabled = true,
          const std::string& adminGroup = kConfigAdminGroupDefault);

   Server(const std::string& address,
          const std::string& port,
          bool authEnabled = true,
          const std::string& adminGroup = kConfigAdminGroupDefault);

   Server(const std::string& address,
          const std::string& port,
          const std::string& certFile,
          const std::string& certKeyFile,
          bool authEnabled = true,
          const std::string& adminGroup = kConfigAdminGroupDefault);

   virtual ~Server() {}

   core::Error init();
   core::Error run(int threadpoolSize);
   void waitUntilStopped();
   void stop();
   boost::asio::io_service& ioService() { return httpServer_->ioService(); }

   boost::posix_time::ptime startTime() const;
   unsigned int totalRequests() const;
   unsigned int connectionCount() const;

private:
   // used to register new REST API endpoints
   core::Error registerStaticEndpoint(const std::string& method,
                                      const std::string& endpoint,
                                      AsyncRestUriHandlerFunction handler,
                                      bool requireAuths = true,
                                      int versionNumber = 1);

   core::Error registerDynamicEndpoint(const std::string& method,
                                       const std::string& endpoint,
                                      AsyncDynamicRestUriHandlerFunction handler,
                                       int versionNumber = 1);

   // wrapper callback that performs root-level REST operations before invoking
   // callback specified in call to registerEndpoint
   void onApiRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection);

   // gets the real and effective user info from the secure_cookie contained in the request
   // or empty string(s) if not available
   // returns true if authorization was successful
   bool getRequestUser(const core::http::Request& request,
                       bool authRequired,
                       std::string* pRealUser,
                       std::string* pEffectiveUser) const;

private:
   enum ServerType { UnixServerType, TCPServerType, SSLServerType };

   // initializer list variables
   std::string unixSocketPath_;
   std::string address_;
   std::string port_;
   std::string certFile_;
   std::string certKeyFile_;
   bool authEnabled_;
   std::string adminGroup_;

   // monotonically increasing request id
   // a uint64 allows un unexhaustable unique identifier
   // that is very cheap to assign (one CAS operation)
   // (it would take eons to exhaust at over 100k requests per second)
   std::atomic<uint64_t> nextRequestId_;

   // statistics
   std::atomic<unsigned int> totalRequests_;
   std::atomic<unsigned int> connectionCount_;

   // other private members
   boost::posix_time::ptime startTime_;
   boost::shared_ptr<core::http::AsyncServer> httpServer_;
   enum ServerType serverType_;
   RestUriHandlers uriHandlers_;
};


} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_SERVER_HPP
