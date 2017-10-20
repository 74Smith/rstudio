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
#include <spawner/SpawnerVersion.hpp>
#include <spawner/Util.hpp>

using namespace rstudio::core ;

namespace rstudio {
namespace spawner {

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

// normally you might want to use a locking scheme for creating a singleton
// however, this is not a problem since we are gauranteed to call this
// in a single-threaded execution context in main
static Server* s_instance = NULL;

Server& server()
{
   if (s_instance) return *s_instance;

   spawner::Config& config = spawner::config();

   // parse the URI we are supposed to listen on and determine what type of server to use
   const std::string& address = config.address();
   if (util::isIpAddress(address))
      s_instance = new Server(address, config.port(), config.authEnabled());
   else
      s_instance = new Server(address, config.authEnabled());

   return *s_instance;
}

Server::Server(const std::string& ipAddr, const std::string& port, bool authEnabled,
               const std::set<std::string>& adminUsers)
   : ipAddress_(ipAddr), port_(port), authEnabled_(authEnabled), adminUsers_(adminUsers),
     nextRequestId_(1), totalRequests_(0), connectionCount_(0)
{
   httpServer_.reset(new http::TcpIpAsyncServer("RStudio Job Spawner", std::string()));
   serverType_ = TCPServerType;

   LOG_DEBUG_MESSAGE("Created TcpIpAsyncServer");

   registerTerminationSignals();
}

Server::Server(const std::string& unixSocketPath, bool authEnabled, const std::set<std::string>& adminUsers)
   : unixSocketPath_(unixSocketPath), authEnabled_(authEnabled), adminUsers_(adminUsers),
     nextRequestId_(1), totalRequests_(0), connectionCount_(0)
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
   registerStaticEndpoint("POST", "/jobs", api::v1::createJob);
   registerStaticEndpoint("GET", "/jobs", api::v1::getJobs);
   registerStaticEndpoint("GET", "/jobs/status", api::v1::getJobStatuses);
   registerDynamicEndpoint("GET", "/jobs/{jobId}", api::v1::getJob);
   registerDynamicEndpoint("GET", "/jobs/{jobId}/status", api::v1::getJobStatus);
   registerDynamicEndpoint("POST", "/jobs/{jobId}/control", api::v1::controlJob);
   registerDynamicEndpoint("GET", "/jobs/{jobId}/output", api::v1::getJobOutput);
   registerDynamicEndpoint("GET", "/jobs/{jobId}/resourceUtilization", api::v1::getJobResourceUtilization);

   // cluster endpoints
   registerStaticEndpoint("GET", "/clusters", api::v1::getClusters);

   // misc endpoints
   registerStaticEndpoint("GET", "/info", api::v1::getInfo);

   return Success();
}

core::Error Server::registerStaticEndpoint(const std::string& method, const std::string& endpoint,
                                           AsyncRestUriHandlerFunction handlerFunc, int versionNumber)
{
   if (httpServer_->isRunning())
   {
      return systemError(boost::system::errc::operation_not_permitted,
                         "registerStaticEndpoint cannot be called while server is running!",
                         ERROR_LOCATION);
   }

   RestUri uri(endpoint, method);
   StaticRestUriHandler handler(uri, StaticVersionedEndpointHandler(versionNumber, handlerFunc));

   uriHandlers_.addStatic(handler);
   return Success();
}

core::Error Server::registerDynamicEndpoint(const std::string& method, const std::string& endpoint,
                                            AsyncDynamicRestUriHandlerFunction handlerFunc, int versionNumber)
{
   if (httpServer_->isRunning())
   {
      return systemError(boost::system::errc::operation_not_permitted,
                         "registerDynamicEndpoint cannot be called while server is running!",
                         ERROR_LOCATION);
   }

   RestUri uri(endpoint, method);
   DynamicRestUriHandler handler(uri, DynamicVersionedEndpointHandler(versionNumber, handlerFunc));

   uriHandlers_.addDynamic(handler);
   return Success();
}

void Server::onApiRequest(boost::shared_ptr<http::AsyncConnection> pConnection)
{
   // increment total request count
   totalRequests_.fetch_add(1);

   const http::Request& request = pConnection->request();

   const std::string& method = request.method();
   std::string path = request.uri();

   // pop the version off of the requested path
   int requestedVersion = 0;
   popVersionFromRequestPath(&path, &requestedVersion);

   // ensure an upper-bound on requested version number
   int curVersion = spawner::version::versionMajor;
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
            new ConnectionContext(pConnection, requestUser, nextRequestId_.fetch_add(1), connectionCount_));

   // log the incoming request
   util::debugLog(context, [&]() { return "Incoming request: " + request.method() + " " + request.uri(); });

   // invoke the handler
   func(context);
}

std::string Server::getRequestUser(const http::Request& request)
{
   std::string user = core::http::secure_cookie::readSecureCookie(request, "user-id");
   if (user.empty())
      util::debugLog([]() { return "Could not read secure cookie username for request"; });
   else if (adminUsers_.count(user) == 1)
   {
      util::debugLog([&]() { return "Received request from admin user " + user +
                                    " - setting user identity to *";});

      // we set the user to * if it's an admin to allow this request to fetch data for all users
      user = "*";
   }

   return user;
}

Error Server::run(int threadPoolSize)
{
   LOG_INFO_MESSAGE("Running server");
   Error error = httpServer_->run(threadPoolSize);

   startTime_ = boost::posix_time::second_clock::universal_time();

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

boost::posix_time::ptime Server::startTime() const
{
   return startTime_;
}

unsigned int Server::totalRequests() const
{
   return totalRequests_;
}

unsigned int Server::connectionCount() const
{
   return connectionCount_;
}

} // namespace spawner
} // namespace rstudio
