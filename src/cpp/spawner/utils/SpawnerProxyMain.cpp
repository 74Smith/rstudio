/*
 * SpawnerProxyMain.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <core/SafeConvert.hpp>
#include <core/system/FileMode.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/TcpIpAsyncClientSsl.hpp>
#include <core/http/AsyncServer.hpp>
#include <core/http/LocalStreamAsyncServer.hpp>
#include <core/http/SslAsyncServer.hpp>
#include <core/http/TcpIpAsyncServer.hpp>

#include <server_core/sessions/SessionSignature.hpp>

#include <spawner/SpawnerConfig.hpp>
#include <spawner/SpawnerKey.hpp>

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
      pConnection(pConnection), pClient(pClient), wroteHeaders(false)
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
   boost::mutex mutex;
   std::queue<std::string> writeBuffer;
   bool wroteHeaders;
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

boost::shared_ptr<http::IAsyncClient> spawnerClient()
{
   if (s_socketType == UnixSocket)
   {
      FilePath socketPath(spawner::config().address());
      return boost::shared_ptr<http::IAsyncClient>(
               new http::LocalStreamAsyncClient(s_httpServer->ioService(), socketPath));
   }
   else
   {
      std::string address = spawner::config().address();

      // if the spawner is configured to listen on all interfaces, we will choose the loopback
      if (address == "0.0.0.0")
         address = "localhost";

      if (s_socketType == TcpSocket)
      {
         return boost::shared_ptr<http::IAsyncClient>(
                  new http::TcpIpAsyncClient(s_httpServer->ioService(),
                                             address,
                                             spawner::config().port()));
      }
      else
      {
         return boost::shared_ptr<http::IAsyncClient>(
                  new http::TcpIpAsyncClientSsl(s_httpServer->ioService(),
                                                address,
                                                spawner::config().port(),
                                                true));
      }
   }
}

void onSpawnerResponse(const http::Response& response,
                       boost::shared_ptr<http::AsyncConnection> pConnection)
{
   http::Response& resp = pConnection->response();
   resp.assign(response);

   pConnection->writeResponse();
}

void onSpawnerError(const Error& error,
                    boost::shared_ptr<http::AsyncConnection> pConnection)
{
   pConnection->writeError(error);
}

void writeChunk(boost::shared_ptr<WriteContext> pConnection);

void onChunkWrote(const boost::system::error_code& ec,
                  boost::shared_ptr<WriteContext> pContext)
{
   if (ec)
   {
      LOG_ERROR(Error(ec, ERROR_LOCATION));
      return;
   }

   LOCK_MUTEX(pContext->mutex)
   {
      bool lastChunk = pContext->writeBuffer.front().empty();
      pContext->writeBuffer.pop();

      if (lastChunk)
      {
         // we wrote the last chunk - close connection
         pContext->pConnection->close();
         return;
      }
   }
   END_LOCK_MUTEX

   // keep writing any queued chunks until we're empty
   writeChunk(pContext);
}

void writeChunk(boost::shared_ptr<WriteContext> pContext)
{
   LOCK_MUTEX(pContext->mutex)
   {
      if (pContext->writeBuffer.empty())
         return;

      const std::string& chunk = pContext->writeBuffer.front();
      std::string formattedChunk = http::util::formatMessageAsHttpChunk(chunk);

      std::vector<boost::asio::const_buffer> buffers;
      buffers.emplace_back(formattedChunk.c_str(), formattedChunk.size());

      pContext->pConnection->asyncWrite(buffers,
                                        boost::bind(onChunkWrote,
                                                    boost::asio::placeholders::error,
                                                    pContext));
   }
   END_LOCK_MUTEX
}

void onHeadersWrote(const boost::system::error_code& ec,
                    boost::shared_ptr<WriteContext> pContext)
{
   if (ec)
   {
      LOG_ERROR(Error(ec, ERROR_LOCATION));
      return;
   }

   // write the first chunk
   writeChunk(pContext);
}

void onSpawnerChunk(const http::Response& response,
                    const std::string& chunk,
                    boost::shared_ptr<WriteContext> pContext)
{
   bool beginWrite = false;

   LOCK_MUTEX(pContext->mutex)
   {
      if (!pContext->wroteHeaders)
      {
         // queue the chunk
         pContext->writeBuffer.emplace(chunk);

         // write the response headers and first chunk
         http::Response& resp = pContext->pConnection->response();
         resp.assign(response);

         pContext->pConnection->writeResponseHeaders(boost::bind(onHeadersWrote, boost::asio::placeholders::error, pContext));
         pContext->wroteHeaders = true;
      }
      else
      {
         // queue the chunk
         pContext->writeBuffer.emplace(chunk);
         if (pContext->writeBuffer.size() == 1)
         {
            // we're the only chunk in the buffer, so we need to initiate a write
            beginWrite = true;
         }
      }
   }
   END_LOCK_MUTEX

   if (beginWrite)
   {
      writeChunk(pContext);
   }
}

void onRequest(boost::shared_ptr<http::AsyncConnection> pConnection)
{
   const http::Request& request = pConnection->request();

   boost::shared_ptr<http::IAsyncClient> pClient = spawnerClient();
   pClient->request().assign(request);

   // update the request host with the correct job spawner port
   // this is especially important for SSL verification, otherwise the SSL connection will fail
   if (s_socketType == TcpSocket || s_socketType == SslSocket)
   {
      std::string host = request.host();
      boost::replace_all(host, s_proxyPort, spawner::config().port());
      pClient->request().setHost(host);
   }
   else
   {
      pClient->request().setHost(spawner::config().address());
   }

   // sign the request
   Error error = server_core::sessions::signRequest(spawner::spawnerKey(), pClient->request(), false);
   if (error)
   {
      LOG_ERROR(error);
      pConnection->writeError(error);
      return;
   }

   // forward it to the job spawner
   boost::shared_ptr<WriteContext> pContext = boost::make_shared<WriteContext>(pConnection, pClient);

   // attempt to read from the connection
   // at this point the client should not be transferring anymore data,
   // but we'll just keep reading (and discarding) the data until we get conn close errors
   // so we can close the proxied connection appropriately (to free any streams)
   pContext->read();

   // proxy the request
   pClient->execute(boost::bind(onSpawnerResponse, _1, pConnection),
                    boost::bind(onSpawnerError, _1, pConnection),
                    boost::bind(onSpawnerChunk, _1, _2, pContext));
}

Error initServer()
{
   spawner::Config& config = spawner::config();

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
         s_httpServer.reset(new http::SslAsyncServer("Job Spawner Proxy", std::string()));

         Error error = boost::static_pointer_cast<http::SslAsyncServer>(s_httpServer)->init(
                  address, s_proxyPort, FilePath(config.certFile()), FilePath(config.certKeyFile()));
         if (error)
            return error;

         s_socketType = SslSocket;

         LOG_INFO_MESSAGE("Listening at https://" + address + ":" + s_proxyPort);
      }
      else
      {
         s_httpServer.reset(new http::TcpIpAsyncServer("Job Spawner Proxy", std::string()));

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
      s_httpServer.reset(new http::LocalStreamAsyncServer("Job Spawner Proxy", std::string(),
                                                          core::system::UserReadWriteMode));

      Error error = boost::static_pointer_cast<http::LocalStreamAsyncServer>(s_httpServer)->init(FilePath("/tmp/spawner-proxy"));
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
   core::system::initializeStderrLog("spawner-proxy", core::system::kLogLevelInfo);

   if (argc > 1)
      s_proxyPort = argv[1];

   // read program options
   spawner::Config& config = spawner::config();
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
   signalSet.add(SIGHUP);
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

   LOG_INFO_MESSAGE("Job Spawner Proxy exiting...");
   return EXIT_SUCCESS;
}

