/*
 * LauncherProxyMain.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#include <boost/asio.hpp>

#include <shared_core/SafeConvert.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/http/ChunkProxy.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/http/AsyncServer.hpp>
#include <core/http/LocalStreamAsyncServer.hpp>
#include <core/http/SslAsyncServer.hpp>
#include <core/http/TcpIpAsyncServer.hpp>

#include <server_core/sessions/SessionSignature.hpp>

#include <launcher/LauncherConfig.hpp>
#include <launcher/LauncherKey.hpp>

#include "LauncherProxyOptions.hpp"

using namespace rstudio;
using namespace rstudio::core;

namespace {

boost::shared_ptr<http::AsyncServer> s_httpServer;
std::string s_proxyPort;

boost::mutex s_mutex;

struct WriteContext : public boost::enable_shared_from_this<WriteContext>
{
   WriteContext(boost::shared_ptr<http::AsyncConnection> pConnection,
                boost::shared_ptr<http::IAsyncClient> pClient) :
      pConnection(pConnection), pClient(pClient)
   {
   }

   void read()
   {
      boost::asio::mutable_buffers_1 buffer(readBuff_, 1);
      pConnection->asyncReadSome(buffer, boost::bind(&WriteContext::onRead,
                                                     shared_from_this(), _1, _2));
   }

   void onRead(const boost::system::error_code& ec, size_t numRead)
   {
      if (ec == boost::system::errc::operation_canceled)
         return;

      if (ec)
      {
         pConnection->close();
         pClient->close();
      }
      else
      {
         read();
      }
   }

   boost::shared_ptr<http::AsyncConnection> pConnection;
   boost::shared_ptr<http::IAsyncClient> pClient;
   char readBuff_[1];
};

boost::condition_variable s_cond;
bool s_stop = false;

enum SocketType
{
   UnixSocket,
   TcpSocket,
   SslSocket
};

SocketType s_socketType;

void signalShutdown()
{
   // signal that we are ready to exit
   boost::unique_lock<boost::mutex> lock(s_mutex);
   s_stop = true;
   s_cond.notify_all();
}

void shutdown()
{
   LOG_INFO_MESSAGE("Stopping server...");

   s_httpServer->stop();
}

void onSignal(int signal)
{
   LOG_INFO_MESSAGE("Received signal " + safe_convert::numberToString(signal));
   signalShutdown();
}

boost::shared_ptr<http::IAsyncClient> launcherClient()
{
   if (s_socketType == UnixSocket)
   {
      FilePath socketPath(job_launcher::config().address());
      return boost::shared_ptr<http::IAsyncClient>(
               new http::LocalStreamAsyncClient(s_httpServer->ioService(), socketPath));
   }
   else
   {
      std::string address = job_launcher::config().address();

      // if the launcher is configured to listen on all interfaces, we will choose the loopback
      if (address == "0.0.0.0")
         address = "localhost";

      if (s_socketType == TcpSocket)
      {
         return boost::shared_ptr<http::IAsyncClient>(
                  new http::TcpIpAsyncClient(s_httpServer->ioService(),
                                             address,
                                             job_launcher::config().port()));
      }
      else
      {
         return boost::shared_ptr<http::IAsyncClient>(
                  new http::TcpIpAsyncClientSsl(s_httpServer->ioService(),
                                                address,
                                                job_launcher::config().port(),
                                                job_launcher::utils::options().verifySslCerts()));
      }
   }
}

void onLauncherResponse(const http::Response& response,
                        boost::shared_ptr<http::AsyncConnection> pConnection)
{
   http::Response& resp = pConnection->response();
   resp.assign(response);

   pConnection->writeResponse();
}

void onLauncherError(const Error& error,
                     boost::shared_ptr<http::AsyncConnection> pConnection)
{
   pConnection->writeError(error);
}

void onRequest(boost::shared_ptr<http::AsyncConnection> pConnection)
{
   const http::Request& request = pConnection->request();

   boost::shared_ptr<http::IAsyncClient> pClient = launcherClient();
   pClient->request().assign(request);

   // update the request host with the correct job launcher port
   // this is especially important for SSL verification, otherwise the SSL connection will fail
   if (s_socketType == TcpSocket || s_socketType == SslSocket)
   {
      std::string host = request.host();
      boost::replace_all(host, s_proxyPort, job_launcher::config().port());
      pClient->request().setHost(host);
   }
   else
   {
      pClient->request().setHost(job_launcher::config().address());
   }

   // sign the request
   Error error = server_core::sessions::signRequest(job_launcher::launcherKey(), pClient->request(), false);
   if (error)
   {
      LOG_ERROR(error);
      pConnection->writeError(error);
      return;
   }

   // forward it to the job launcher
   boost::shared_ptr<WriteContext> pContext = boost::make_shared<WriteContext>(pConnection, pClient);

   // attempt to read from the connection
   // at this point the client should not be transferring anymore data,
   // but we'll just keep reading (and discarding) the data until we get conn close errors
   // so we can close the proxied connection appropriately (to free any streams)
   pContext->read();

   // proxy the request
   boost::shared_ptr<http::ChunkProxy> chunkProxy(new http::ChunkProxy(pConnection));
   chunkProxy->proxy(pClient);
   pClient->execute(boost::bind(onLauncherResponse, _1, pConnection),
                    boost::bind(onLauncherError, _1, pConnection));
}

Error initServer()
{
   job_launcher::Config& config = job_launcher::config();

   // parse the URI we are supposed to listen on and determine what type of server to use
   const std::string& address = config.address();
   if (http::util::isNetworkAddress(address))
   {
      const std::string& port = config.port();
      if (s_proxyPort.empty())
         s_proxyPort = safe_convert::numberToString(safe_convert::stringTo<int>(port, 5559) - 1);

      // TCP/IP servers
      if (config.enableSsl())
      {
         s_httpServer.reset(new http::SslAsyncServer("Job Launcher Proxy", std::string()));

         Error error = boost::static_pointer_cast<http::SslAsyncServer>(s_httpServer)->init(
                  address, s_proxyPort, FilePath(config.certFile()), FilePath(config.certKeyFile()));
         if (error)
            return error;

         s_socketType = SslSocket;

         LOG_INFO_MESSAGE("Listening at https://" + address + ":" + s_proxyPort);
      }
      else
      {
         s_httpServer.reset(new http::TcpIpAsyncServer("Job Launcher Proxy", std::string()));

         Error error = boost::static_pointer_cast<http::TcpIpAsyncServer>(s_httpServer)->init(address, s_proxyPort);
         if (error)
            return error;

         s_socketType = TcpSocket;

         LOG_INFO_MESSAGE("Listening at http://" + address + ":" + s_proxyPort);
      }
   }
   else
   {
      // Unix Domain Socket server
      s_httpServer.reset(new http::LocalStreamAsyncServer("Job Launcher Proxy", std::string(),
                                                          core::FileMode::USER_READ_WRITE));

      Error error = boost::static_pointer_cast<http::LocalStreamAsyncServer>(s_httpServer)->init(FilePath("/tmp/launcher-proxy"));
      if (error)
         return error;

      s_socketType = UnixSocket;

      LOG_INFO_MESSAGE("Listening at Unix Domain Socket: " + address);
   }

   return Success();
}

} // anonymous namespace

int main(int argc, char** argv)
{
   core::log::setProgramId("launcher-proxy");
   core::system::initializeStderrLog("launcher-proxy", core::log::LogLevel::INFO);

   // read program options
   std::ostringstream osWarnings;
   ProgramStatus status = job_launcher::utils::options().read(argc, argv, osWarnings);
   std::string optionsWarnings = osWarnings.str();

   if (!optionsWarnings.empty())
      program_options::reportWarnings(optionsWarnings, ERROR_LOCATION);

   if (status.exit())
      return status.exitCode();

   s_proxyPort = job_launcher::utils::options().port();
   // read program options
   job_launcher::Config& config = job_launcher::config();
   Error error = config.read();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   // initialize http server
   LOG_INFO_MESSAGE("Initializing proxy server...");
   error = initServer();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }
   LOG_INFO_MESSAGE("Proxy initialized");

   // setup request handler
   s_httpServer->setDefaultHandler(onRequest);

   // start forwarding requests
   error = s_httpServer->run();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }
   LOG_INFO_MESSAGE("Proxy running...");

   // register signal handlers
   boost::asio::signal_set signalSet(s_httpServer->ioService());
   signalSet.add(SIGINT);
   signalSet.add(SIGTERM);
   signalSet.async_wait(boost::bind(&onSignal, _2));

   // wait until we are told to exit
   boost::unique_lock<boost::mutex> lock(s_mutex);
   if (!s_stop)
   {
      s_cond.wait(lock, [&]{return s_stop;});
   }
   shutdown();

   // stop http server
   s_httpServer->waitUntilStopped();

   LOG_INFO_MESSAGE("Job Launcher Proxy exiting...");
   return EXIT_SUCCESS;
}

