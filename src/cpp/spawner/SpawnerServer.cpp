/*
 * SpawnerServer.cpp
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
#include <iostream>

#include <core/Error.hpp>
#include <core/FileLock.hpp>
#include <core/http/TcpIpAsyncServer.hpp>
#include <core/http/LocalStreamAsyncServer.hpp>
#include <core/http/SecureCookie.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/text/TemplateFilter.hpp>

#include <spawner/SpawnerApi.hpp>
#include <spawner/SpawnerConfig.hpp>
#include <spawner/SpawnerServer.hpp>
#include <spawner/Util.hpp>

#include "SpawnerVersion.hpp"

using namespace rstudio::core ;

namespace rstudio {
namespace spawner {

bool isAddress(const std::string& str)
{
   // check for address of form XXX.XXX.XXX.XXX:XXXXX
   // note we do not validate that this is actually a VALID IP address
   // we just check if this is in the form of an IP address
   boost::regex re("\\b\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}\\b:\\d{1,5}");
   boost::smatch matches ;
   return boost::regex_match(str, matches, re);

}

bool popVersionFromRequestPath(std::string* pRequestPath, int* pOutVersion)
{
   // check path for form /vX/resource
   boost::regex re("(\\/v([\\d]+))(\\/?[\\S]*)");
   boost::smatch matches ;
   if (boost::regex_match(*pRequestPath, matches, re))
   {
      std::string versionStr = matches[1];
      std::string versionNum = matches[2];
      boost::algorithm::replace_first(*pRequestPath, versionStr, "");
      *pOutVersion = safe_convert::stringTo<int>(versionNum, 0);
      return true;
   }
   return false;
}

void writeNotFoundError(const boost::shared_ptr<http::AsyncConnection>& pConnection)
{
   http::Response& response = pConnection->response();
   response.setStatusCode(http::status::NotFound);
   pConnection->writeResponse();
}

void writeUnauthorizedError(const boost::shared_ptr<http::AsyncConnection>& pConnection)
{
   http::Response& response = pConnection->response();
   response.setStatusCode(http::status::Unauthorized);
   pConnection->writeResponse();
}

// normally you might want to used a locking scheme for creating a singleton
// however, this is not a problem since we are gauranteed to call this
// in a single-threaded execution context in main
static Server* s_instance = NULL;

Server& server()
{
   if (s_instance) return *s_instance;

   spawner::Config& config = spawner::config();

   // parse the URI we are supposed to listen on and determine what type of server to use
   const std::string& address = config.address();
   bool isAddr = isAddress(address);
   if (isAddr)
   {
      size_t colonPos = address.find(':');
      if (colonPos == std::string::npos)
      {
         std::string err = "Server address specified does not contain a colon and is invalid.";
         LOG_ERROR_MESSAGE(err);

         // this should not happen and indicates a severe error
         // exit immediately by throwing an exception
         throw std::runtime_error(err);
      }

      std::string ipAddr = address.substr(0, colonPos);
      std::string port = address.substr(colonPos + 1);
      s_instance = new Server(ipAddr, port, config.authEnabled());
   }
   else
      s_instance = new Server(address, config.authEnabled());

   return *s_instance;
}

Server::Server(const std::string& ipAddr, const std::string& port, bool authEnabled)
   : ipAddress_(ipAddr), port_(port), authEnabled_(authEnabled), nextRequestId_(0)
{
   httpServer_.reset(new http::TcpIpAsyncServer("RStudio Job Spawner", std::string()));
   serverType_ = TCPServerType;

   LOG_DEBUG_MESSAGE("Created TcpIpAsyncServer");

   registerTerminationSignals();
}

Server::Server(const std::string& unixSocketPath, bool authEnabled)
   : unixSocketPath_(unixSocketPath), authEnabled_(authEnabled), nextRequestId_(0)
{
   httpServer_.reset(new http::LocalStreamAsyncServer("RStudio Job Spawner", std::string(),
                                                      core::system::UserReadWriteMode));
   serverType_ = UnixServerType;
   LOG_DEBUG_MESSAGE("Created LocalStreamAsyncServer");

   registerTerminationSignals();
}

void Server::registerTerminationSignals()
{
   // construct the signal set
   terminationSignalSet_.reset(new boost::asio::signal_set(httpServer_->ioService()));

   // wait for termination signals
   addTerminationSignal(SIGINT);
   addTerminationSignal(SIGTERM);
   addTerminationSignal(SIGHUP);
   addTerminationSignal(SIGQUIT);
   addTerminationSignal(SIGUSR1);
   addTerminationSignal(SIGUSR2);
   terminationSignalSet_->async_wait(boost::bind(&Server::handleTerminationSignal,
                                                 this, boost::asio::placeholders::error, _2));
   LOG_DEBUG_MESSAGE("Registered termination signals");
}

Error Server::init()
{
   // init takes different arguments based on the type of server it is
   // cast it to the correct type and call the correct init method
   Error error;
   if (serverType_ == TCPServerType)
   {
      LOG_INFO_MESSAGE("Initializing TcpIpAsyncServer with IP " + ipAddress_ + " and port " + port_);
      error = boost::static_pointer_cast<http::TcpIpAsyncServer>(httpServer_)->init(ipAddress_, port_);
   }
   else
   {
      FilePath socketFile(unixSocketPath_);
      LOG_INFO_MESSAGE("Initializing LocalStreamAsyncServer with unix socket path " + socketFile.absolutePath());
      error = boost::static_pointer_cast<http::LocalStreamAsyncServer>(httpServer_)->init(socketFile);
   }

   if (error)
      return error;

   // set the default handler to manage our API routing ourselves
   // the API exposed by the server impl is not rich enough to offer
   // versioning and method (verb) overrides
   httpServer_->setDefaultHandler(boost::bind(&Server::onApiRequest, this, _1));

   // register api endpoints
   // job endpoints
   registerStaticEndpoint("POST", "/jobs", api::createJob_v1);
   registerStaticEndpoint("GET", "/jobs", api::getJobs_v1);
   registerStaticEndpoint("GET", "/jobs/status", api::getJobStatuses_v1);
   registerDynamicEndpoint("GET", "/jobs/{jobId}", api::getJob_v1);
   registerDynamicEndpoint("GET", "/jobs/{jobId}/status", api::getJobStatus_v1);
   registerDynamicEndpoint("POST", "/jobs/{jobId}/control", api::controlJob_v1);
   registerDynamicEndpoint("GET", "/jobs/{jobId}/output", api::getJobOutput_v1);
   registerDynamicEndpoint("GET", "/jobs/{jobId}/resourceUtilization", api::getJobResourceUtilization_v1);

   // cluster endpoints
   registerStaticEndpoint("GET", "/clusters", api::getClusters_v1);

   // misc endpoints
   registerStaticEndpoint("GET", "/info", api::getInfo_v1);

   return Success();
}

void Server::registerStaticEndpoint(const std::string& method, const std::string& endpoint,
                                    AsyncRestUriHandlerFunction handlerFunc, int versionNumber)
{
   if (httpServer_->isRunning())
      throw std::runtime_error("registerEndpoint cannot be called while server is running!");

   RestUri uri(endpoint, method);
   StaticRestUriHandler handler(uri, StaticVersionedEndpointHandler(versionNumber, handlerFunc));

   uriHandlers_.addStatic(handler);
}

void Server::registerDynamicEndpoint(const std::string& method, const std::string& endpoint,
                                     AsyncDynamicRestUriHandlerFunction handlerFunc, int versionNumber)
{
   if (httpServer_->isRunning())
      throw std::runtime_error("registerEndpoint cannot be called while server is running!");

   RestUri uri(endpoint, method);
   DynamicRestUriHandler handler(uri, DynamicVersionedEndpointHandler(versionNumber, handlerFunc));

   uriHandlers_.addDynamic(handler);
}

void Server::onApiRequest(boost::shared_ptr<http::AsyncConnection> pConnection)
{
   const http::Request& request = pConnection->request();

   const std::string& method = request.method();
   std::string path = request.uri();

   // pop the version off of the requested path
   int requestedVersion = 0;
   popVersionFromRequestPath(&path, &requestedVersion);

   // ensure an upper-bound on requested version number
   int curVersion = spawner::version().versionMajor();
   if ((curVersion == 0 && requestedVersion > 1) ||
       (curVersion != 0 && requestedVersion > curVersion))
   {
      return writeNotFoundError(pConnection);
   }

   // find the correct handler to service this request
   AsyncRestUriHandlerFunction func = uriHandlers_.handlerFor(method, path, requestedVersion);
   if (!func)
      return writeNotFoundError(pConnection);

   // perform authorization before invoking the registered handler
   std::string requestUser;
   if (authEnabled_)
   {
      requestUser = getRequestUser(request);
      if (requestUser.empty())
         return writeUnauthorizedError(pConnection);
   }
   else
      requestUser = "*";

   // construct connection context
   boost::shared_ptr<ConnectionContext> context(
            new ConnectionContext(pConnection, requestUser, nextRequestId_.fetch_add(1)));

   // log the incoming request
   util::debugLog(context, [&]() { return "Incoming request: " + request.method() + " " + request.uri(); });

   // invoke the handler
   func(context);
}

std::string Server::getRequestUser(const http::Request& request)
{
   std::string user = core::http::secure_cookie::readSecureCookie(request, "user-id");
   if (user.empty())
      util::debugLog([]() { return"Could not read secure cookie username for request"; });

   return user;
}

Error Server::run(int threadPoolSize)
{
   LOG_INFO_MESSAGE("Running server");
   Error error = httpServer_->run(threadPoolSize);
   return error;
}

void Server::stop()
{
   LOG_INFO_MESSAGE("Stopping server");
   httpServer_->stop();
}

void Server::waitUntilStopped()
{
   httpServer_->waitUntilStopped();
}

void Server::addTerminationSignal(int sig)
{
   boost::system::error_code ec;
   terminationSignalSet_->add(sig, ec);
   if (ec)
   {
      Error error(ec, ERROR_LOCATION);
      error.addProperty("signal", sig);
      LOG_ERROR(error);
   }
}

void Server::handleTerminationSignal(const boost::system::error_code& ec, int signal)
{
   if (!ec)
   {
      std::string signalStr = safe_convert::numberToString<int>(signal);
      LOG_INFO_MESSAGE("Received signal " + signalStr);
      stop();
   }
   else
   {
      LOG_ERROR(Error(ec, ERROR_LOCATION));
   }
}

} // namespace spawner
} // namespace rstudio
