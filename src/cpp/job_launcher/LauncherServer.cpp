/*
 * LauncherServer.cpp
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

#include <launcher/LauncherConfig.hpp>

#include <iostream>

#include <core/Error.hpp>
#include <core/FileLock.hpp>
#include <core/http/SslAsyncServer.hpp>
#include <core/http/TcpIpAsyncServer.hpp>
#include <core/http/LocalStreamAsyncServer.hpp>
#include <core/http/Util.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/text/TemplateFilter.hpp>

#include <server_core/http/SecureCookie.hpp>
#include <server_core/sessions/SessionSignature.hpp>

#include <launcher/LauncherApi.hpp>
#include <launcher/LauncherServer.hpp>
#include <launcher/LauncherVersion.hpp>
#include <launcher/Util.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {

namespace {

const char* kLauncherPublicKey =
      "-----BEGIN PUBLIC KEY-----\n"
      "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEAznAkfUUo3rHbAgdpmrsH\n"
      "6+9FMqMwNRDVTfG9nH0jQ6L3pkKfUTr26DSyBe1w07w48J+DzhyNcTWV2SzcKOVp\n"
      "IZPItWIHc3AnhvEgtoVze6Nq+uuZFG9g9ACJenli2o04OH5n3LectE7ykb6UoEA8\n"
      "yCTrLMqwTnZ3DMudEny+m0YurTooW/IRQSr6LhKtZpZ1RzCDy692Y90AB0hnBn54\n"
      "4sCJhVXWwUgN7reXdcA6Jx0jXVZlvMq2D3j1o0335IKEp1l6ipDK0AET7eGZTlzT\n"
      "ZmnBYcPPS9iJgrAdyJIXNm052SdOnTF0Wlw1OE+c2wL2G8q7rJgnI+9heQIKm1xB\n"
      "AwIDAQAB\n"
      "-----END PUBLIC KEY-----";

bool isAdmin(const std::string& user,
             const std::string& group)
{
   // if no admin group is specified, no one is an admin
   if (group.empty())
      return false;

   bool belongs;

   core::system::user::User userObj;
   Error error = core::system::user::userFromUsername(user, &userObj);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   error = core::system::userBelongsToGroup(userObj, group, &belongs);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   return belongs;
}

std::string removeQueryString(const std::string& uri)
{
   size_t queryPos = uri.find('?');
   if (queryPos != std::string::npos)
   {
      return uri.substr(0, queryPos);
   }

   return uri;
}

// regex statically initialized because init is expensive
boost::regex s_versionRegex("(\\/v([\\d]+))(\\/?[\\S]*)");
bool popVersionFromRequestPath(std::string* pRequestPath,
                               int* pOutVersion)
{
   // check path for form /vX/resource
   boost::smatch matches ;
   if (boost::regex_match(*pRequestPath, matches, s_versionRegex))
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
static Server* s_instance = nullptr;

} // anonymous namespace

Server& server()
{
   if (s_instance) return *s_instance;

   job_launcher::Config& config = job_launcher::config();

   // parse the URI we are supposed to listen on and determine what type of server to use
   const std::string& address = config.address();
   if (http::util::isNetworkAddress(address))
   {
      // TCP/IP servers
      if (config.enableSsl())
      {
         s_instance = new Server(address, config.port(), config.certFile(), config.certKeyFile(),
                                 config.authEnabled(), config.adminGroup());
      }
      else
         s_instance = new Server(address, config.port(), config.authEnabled(), config.adminGroup());
   }
   else
   {
      // Unix Domain Socket server
      s_instance = new Server(address, config.authEnabled(), config.adminGroup());
   }

   return *s_instance;
}

// Next Request ID starts at 2 since the first two reqests are Version (0) and Bootstrap(1).
Server::Server(const std::string& address,
               const std::string& port,
               bool authEnabled,
               const std::string& adminGroup)
   : address_(address), port_(port), authEnabled_(authEnabled), adminGroup_(adminGroup),
     nextRequestId_(2), totalRequests_(0), connectionCount_(0)
{
   httpServer_.reset(new http::TcpIpAsyncServer("RStudio Job Launcher", std::string()));
   serverType_ = TCPServerType;
   LOG_DEBUG_MESSAGE("Created TcpIpAsyncServer");
}

// Next Request ID starts at 2 since the first two reqests are Version (0) and Bootstrap(1).
Server::Server(const std::string& address,
               const std::string& port,
               const std::string& certFile,
               const std::string& certKeyFile,
               bool authEnabled,
               const std::string& adminGroup)
   : address_(address), port_(port), certFile_(certFile), certKeyFile_(certKeyFile),
     authEnabled_(authEnabled), adminGroup_(adminGroup), nextRequestId_(2), totalRequests_(0),
     connectionCount_(0)
{
   httpServer_.reset(new http::SslAsyncServer("RStudio Job Launcher", std::string()));
   serverType_ = SSLServerType;
   LOG_DEBUG_MESSAGE("Created SslAsyncServer");
}

// Next Request ID starts at 2 since the first two reqests are Version (0) and Bootstrap(1).
Server::Server(const std::string& unixSocketPath, bool authEnabled, const std::string& adminGroup)
   : unixSocketPath_(unixSocketPath), authEnabled_(authEnabled), adminGroup_(adminGroup),
     nextRequestId_(2), totalRequests_(0), connectionCount_(0)
{
   httpServer_.reset(new http::LocalStreamAsyncServer("RStudio Job Launcher", std::string(),
                                                      core::system::UserReadWriteMode));
   serverType_ = UnixServerType;
   LOG_DEBUG_MESSAGE("Created LocalStreamAsyncServer");
}

Error Server::init()
{
   // init takes different arguments based on the type of server it is
   // cast it to the correct type and call the correct init method
   Error error;
   if (serverType_ == TCPServerType)
   {
      LOG_INFO_MESSAGE("Initializing TcpIpAsyncServer with address " + address_ + " and port " + port_);
      error = boost::static_pointer_cast<http::TcpIpAsyncServer>(httpServer_)->init(address_, port_);
   }
   else if (serverType_ == SSLServerType)
   {
      LOG_INFO_MESSAGE("Initializing SslAsyncServer with address " + address_ + " and port " + port_);
      error = boost::static_pointer_cast<http::SslAsyncServer>(httpServer_)->
            init(address_, port_, FilePath(certFile_), FilePath(certKeyFile_));
   }
   else
   {
      FilePath socketFile(unixSocketPath_);
      LOG_INFO_MESSAGE("Initializing LocalStreamAsyncServer with unix socket path " +
                       socketFile.absolutePath());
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
   registerDynamicEndpoint("GET", "/jobs/{jobId}/network", api::v1::getJobNetwork);

   // cluster endpoints
   registerStaticEndpoint("GET", "/clusters", api::v1::getClusters);

   // misc endpoints
   registerStaticEndpoint("GET", "/info", api::v1::getInfo);
   registerStaticEndpoint("GET", "/status", api::v1::getStatus, false);
   registerStaticEndpoint("GET", "/user", api::v1::getUser);

   return Success();
}

core::Error Server::registerStaticEndpoint(const std::string& method,
                                           const std::string& endpoint,
                                           AsyncRestUriHandlerFunction handlerFunc,
                                           bool requiresAuth,
                                           int versionNumber)
{
   if (httpServer_->isRunning())
   {
      return systemError(boost::system::errc::operation_not_permitted,
                         "registerStaticEndpoint cannot be called while server is running!",
                         ERROR_LOCATION);
   }

   RestUri uri(endpoint, method, requiresAuth);
   StaticRestUriHandler handler(uri, StaticVersionedEndpointHandler(versionNumber, handlerFunc));

   uriHandlers_.addStatic(handler);
   return Success();
}

core::Error Server::registerDynamicEndpoint(const std::string& method,
                                            const std::string& endpoint,
                                            AsyncDynamicRestUriHandlerFunction handlerFunc,
                                            int versionNumber)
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

   // the path should be the request uri without any query string
   // as the query string (if any) is irrelevant to routing
   std::string path = removeQueryString(request.uri());

   // strip off any trailing slashes
   boost::trim_right_if(path, boost::is_any_of("/"));

   // pop the version off of the requested path
   int requestedVersion = 0;
   popVersionFromRequestPath(&path, &requestedVersion);

   // ensure an upper-bound on requested version number
   int curVersion = job_launcher::version::versionMajor;
   if ((curVersion == 0 && requestedVersion > 1) ||
       (curVersion != 0 && requestedVersion > curVersion))
   {
      return writeNotFoundError(pConnection);
   }

   // find the correct handler to service this request
   RestUri uri;
   AsyncRestUriHandlerFunction func;
   bool found = uriHandlers_.handlerFor(method,
                                        path,
                                        requestedVersion,
                                        &uri,
                                        &func);
   if (!found)
      return writeNotFoundError(pConnection);

   // check to see if this endpoint requires authorization - if not, we will also
   // not require the request to be signed
   // some static endpoints (such as /version) do not require auth
   // to allow end-users to sanity-check their version and do load balancing health checks
   bool authRequired = uri.requiresAuth();

#ifndef RSTUDIO_LAUNCHER_NO_SIGNATURES
   if (authRequired)
   {
      // validate required message signature
      Error error = server_core::sessions::verifyRequestSignature(kLauncherPublicKey, request, false);
      if (error)
      {
         LOG_ERROR(error);
         return writeUnauthorizedError(pConnection);
      }
   }
#endif

   // perform authorization before invoking the registered handler (if required)
   std::string realUser, effectiveUser;
   bool successfulAuth = getRequestUser(request, authRequired, &realUser, &effectiveUser);
   if (!successfulAuth)
   {
      LOG_ERROR_MESSAGE("No authorization provided for request: " + request.method() + " " + request.uri());
      return writeUnauthorizedError(pConnection);
   }

   // construct connection context
   boost::shared_ptr<RoutingConnectionContext> context(
            new RoutingConnectionContext(pConnection,
                                         LauncherUser(realUser, effectiveUser),
                                         nextRequestId_.fetch_add(1),
                                         connectionCount_));

   // log the incoming request
   util::debugLog(context, [&]() { return "Incoming request: " + request.method() + " " + request.uri(); });

   // invoke the handler
   func(context);
}

bool Server::getRequestUser(const http::Request& request,
                            bool authRequired,
                            std::string* pRealUser,
                            std::string* pEffectiveUser) const
{
   // attempt to read bearer token first
   const std::string& authHeader = request.headerValue("Authorization");

   if (!authHeader.empty())
   {
      size_t pos = authHeader.find("Bearer");
      size_t tokenPos = pos + 7;
      if (pos != std::string::npos && authHeader.size() > tokenPos)
      {
         std::string token = authHeader.substr(tokenPos);
         *pRealUser = core::http::secure_cookie::readSecureCookie(token);
      }
   }

   if (pRealUser->empty())
   {
      // no bearer token found - attempt to read auth token from cookie
      *pRealUser = core::http::secure_cookie::readSecureCookie(request, "user-id");
   }

   if (pRealUser->empty())
   {
      util::debugLog([]() { return "Could not read secure cookie username for request"; });
   }
   else if (isAdmin(*pRealUser, adminGroup_))
   {
      util::debugLog([&]() { return "Received request from admin user " + *pRealUser +
                                    " - setting effective user identity to *";});

      // we set the effective user to * if it's an admin to allow this request to fetch data for all users
      *pEffectiveUser = "*";
   }
   else
   {
      *pEffectiveUser = *pRealUser;
   }

   bool successfulAuth = !pRealUser->empty();
   if (!authEnabled_ || !authRequired)
   {
      // authorization completely disabled or auth not required for this endpoint
      // simply provide full admin privileges
      *pEffectiveUser = "*";
      successfulAuth = true;
   }

   return successfulAuth;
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
   LOG_INFO_MESSAGE("Stopping http server");
   httpServer_->stop();
}

void Server::waitUntilStopped()
{
   httpServer_->waitUntilStopped();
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

} // namespace job_launcher
} // namespace rstudio
