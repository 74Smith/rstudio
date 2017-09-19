/*
 * SpawnerServer.hpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#ifndef SPAWNER_SERVER_HPP
#define SPAWNER_SERVER_HPP

#include <boost/utility.hpp>

#include <boost/asio/signal_set.hpp>

#include <core/http/AsyncConnection.hpp>
#include <core/http/AsyncUriHandler.hpp>
#include <core/http/LocalStreamAsyncServer.hpp>

namespace rstudio {

namespace core {
   class Error;
}

namespace spawner {

// singleton
class Server;
Server& server();

// server
class Server : boost::noncopyable
{
private:
   Server();
   friend Server& server();
public:
   virtual ~Server() {}

   core::Error init();
   core::Error run();
   void waitUntilStopped();
   boost::asio::io_service& ioService() { return httpServer_->ioService(); }

private:
   void stopServer();
   void addTerminationSignal(int sig);
   void handleTerminationSignal(const boost::system::error_code& ec, int signal);

   // used to register new REST API endpoints
   void registerEndpoint(const std::string& method, const std::string& endpoint,
                         core::http::AsyncUriHandlerFunction handler, int versionNumber = 1);

   // wrapper callback that performs root-level REST operations before invoking
   // callback specified in call to registerEndpoint
   void onApiRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection);

   bool checkForTimeout();
   void recordLastRequestTime();
   boost::posix_time::ptime now();

private:
   enum ServerType { UnixServerType, TCPServerType };

   struct VersionedEndpoint
   {
      VersionedEndpoint(int versionNumber, core::http::AsyncUriHandlerFunction endpointHandler)
         : VersionNumber(versionNumber), EndpointHandler(endpointHandler) {}

      int VersionNumber;
      core::http::AsyncUriHandlerFunction EndpointHandler;
   };

   std::string ipAddress_;
   std::string port_;
   boost::shared_ptr<core::http::AsyncServer> httpServer_;
   boost::shared_ptr<boost::asio::signal_set> terminationSignalSet_;
   boost::posix_time::ptime lastRequestTime_;
   enum ServerType serverType_;

   typedef std::map<std::string, std::vector<VersionedEndpoint> > EndpointMap;
   EndpointMap endpoints_;


};


} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_SERVER_HPP
