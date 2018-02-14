/*
 * ServerSessionProxy.cpp
 *
 * Copyright (C) 2009-16 by RStudio, Inc.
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

#include <server/ServerSessionProxy.hpp>

#include <vector>
#include <sstream>
#include <map>

#include <boost/regex.hpp>
#include <boost/algorithm/string/join.hpp>

#include <boost/date_time/posix_time/posix_time.hpp>

#include <boost/foreach.hpp>
#include <boost/thread/mutex.hpp>
#include <boost/thread/thread.hpp>
#include <boost/thread/thread_time.hpp>

#include <boost/algorithm/string/predicate.hpp>

#include <core/Error.hpp>
#include <core/BoostErrors.hpp>
#include <core/Log.hpp>
#include <core/Thread.hpp>
#include <core/WaitUtils.hpp>
#include <core/RegexUtils.hpp>

#include <core/http/SocketUtils.hpp>
#include <core/http/SocketProxy.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/http/Util.hpp>
#include <core/http/URL.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/PosixGroup.hpp>
#include <core/system/PosixUser.hpp>
#include <core/r_util/RSessionContext.hpp>

#include <core/json/JsonRpc.hpp>

#include <session/SessionConstants.hpp>
#include <session/SessionLocalStreams.hpp>
#include <session/SessionInvalidScope.hpp>

#include <server/auth/ServerValidateUser.hpp>
#include <server/auth/ServerAuthHandler.hpp>

#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerErrorCategory.hpp>

#include <server/ServerSessionManager.hpp>
#include "ServerActivation.hpp"

#include <server/ServerConstants.hpp>

#include "ServerSpawner.hpp"

using namespace rstudio::core ;

namespace rstudio {
namespace server {
namespace session_proxy {
   
namespace {

Error launchSessionRecovery(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      const http::Request& request,
      bool firstAttempt,
      const r_util::SessionContext& context)
{
   // if this request is marked as requiring an existing
   // session then return session unavilable error
   if (requiresSession(request))
      return Error(server::errc::SessionUnavailableError, ERROR_LOCATION);

   // if the session scope is marked as invalid then return
   // invalid session scope error
   core::r_util::SessionScopeState state =
         session::collectInvalidScope(context);
   if (state != core::r_util::ScopeValid)
   {
       Error error(server::errc::InvalidSessionScopeError, ERROR_LOCATION);
       error.addProperty("state", state);
       return error;
   }

   // recreate streams dir if necessary
   Error error = session::local_streams::ensureStreamsDir();
   if (error)
      LOG_ERROR(error);

   // attempt to launch the session only if this is the first recovery attempt
   if (firstAttempt)
      return sessionManager().launchSession(ptrConnection->ioService(), 
            context, request);
   else
      return Success();
}

http::ConnectionRetryProfile sessionRetryProfile(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      const r_util::SessionContext& context)
{
   http::ConnectionRetryProfile retryProfile;
   retryProfile.retryInterval = boost::posix_time::milliseconds(25);
   retryProfile.maxWait = boost::posix_time::seconds(10);
   retryProfile.recoveryFunction = boost::bind(launchSessionRecovery,
                                               ptrConnection, _1, _2, context);
   return retryProfile;
}

ProxyFilter s_proxyFilter;

ProxyRequestFilter s_proxyRequestFilter;

bool applyProxyFilter(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      const r_util::SessionContext& context)
{
   if (s_proxyFilter)
      return s_proxyFilter(ptrConnection, context);
   else
      return false;
}

SessionContextSource s_sessionContextSource;

bool sessionContextForRequest(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      const std::string& username,
      r_util::SessionContext* pSessionContext)
{
   if (s_sessionContextSource)
   {
      return s_sessionContextSource(ptrConnection, username, pSessionContext);
   }
   else
   {
      *pSessionContext = r_util::SessionContext(username);
      return true;
   }
}

void handleProxyResponse(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      const r_util::SessionContext& context,
      const http::Response& response)
{
   // if there was a launch pending then remove it
   sessionManager().removePendingLaunch(context);

   // write the response
   ptrConnection->writeResponse(response);
}

class LocalhostAsyncClient : public http::TcpIpAsyncClient
{
public:
   LocalhostAsyncClient(boost::asio::io_service& ioService,
                        const std::string& address,
                        const std::string& port)
      : http::TcpIpAsyncClient(ioService, address, port)
   {
   }

private:
   // detect when we've got the whole response and force a response and a
   // close of the socket (this is because the current version of httpuv
   // expects a close from the client end of the socket). however, don't
   // do this for Jetty (as it often doesn't send a Content-Length header)
   virtual bool stopReadingAndRespond()
   {
      std::string server = response_.headerValue("Server");
      if (boost::algorithm::contains(server, "Jetty"))
      {
         return false;
      }
      else
      {
         return response_.body().length() >= response_.contentLength();
      }
   }

   // ensure that we don't close the connection when a websockets
   // upgrade is taking place
   virtual bool keepConnectionAlive()
   {
      return response_.statusCode() == http::status::SwitchingProtocols;
   }
};


void rewriteLocalhostAddressHeader(const std::string& headerName,
                                   const http::Request& originalRequest,
                                   const std::string& port,
                                   const std::string& baseAddress,
                                   http::Response* pResponse)
{
   // get the address and the proxied address
   std::string address = pResponse->headerValue(headerName);
   std::string proxiedAddress = "http://" + baseAddress + ":" + port;
   std::string portPath = "/p/" + port;

   // relative address, just prepend port
   if (boost::algorithm::starts_with(address, "/"))
   {
      address = portPath + address;
   }
   // proxied address, substitute base url
   else if (boost::algorithm::starts_with(address, proxiedAddress))
   {
      // find the base url from the original request
      std::string originalUri = originalRequest.absoluteUri();
      std::string::size_type pos = originalUri.find(portPath);
      if (pos != std::string::npos) // precaution, should always be true
      {
          // substitute the base url for the proxied address
         std::string baseUrl = originalUri.substr(0, pos + portPath.length());
         address = baseUrl + address.substr(proxiedAddress.length());
      }
   }

   // replace the header (no-op if both of the above tests fail)
   pResponse->replaceHeader(headerName, address);
}

bool isSparkUIResponse(const http::Response& response)
{
   using namespace boost::algorithm;
   return contains(response.headerValue("Server"), "Jetty") &&
          contains(response.body(), "<img src=\"/static/spark-logo") &&
          contains(response.body(), "<div class=\"navbar navbar-static-top\">");
}

void sendSparkUIResponse(
      const http::Response& response,
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   std::string path = ptrConnection->request().path();
   size_t slashes = std::count(path.begin(), path.end(), '/');
   size_t up = slashes >= 4 ? (slashes - 3) : 0;
   std::vector<std::string> dirs;
   for (size_t i=0; i<up; i++)
      dirs.push_back("..");
   std::string prefix = boost::algorithm::join(dirs, "/");

   http::Response fixedResponse;
   fixedResponse.assign(response);
   std::string body = response.body();
   boost::algorithm::replace_all(body,
                              "href=\"/",
                              "href=\"" + prefix + "/");
   boost::algorithm::replace_all(body,
                                 "<script src=\"/",
                                 "<script src=\"" + prefix + "/");
   boost::algorithm::replace_all(body,
                                 "<img src=\"/",
                                 "<img src=\"" + prefix + "/");
   fixedResponse.setBody(body);
   ptrConnection->writeResponse(fixedResponse);
}

void handleLocalhostResponse(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      boost::shared_ptr<http::IAsyncClient> ptrLocalhost,
      const std::string& port,
      const std::string& baseAddress,
      const http::Response& response)
{
   // check for upgrade to websockets
   if (response.statusCode() == http::status::SwitchingProtocols)
   {
      // write the response but don't close the connection
      ptrConnection->writeResponse(response, false);

      // cast to generic socket types
      boost::shared_ptr<http::Socket> ptrClient =
         boost::static_pointer_cast<http::Socket>(ptrConnection);
      boost::shared_ptr<http::Socket> ptrServer =
         boost::static_pointer_cast<http::Socket>(ptrLocalhost);

      // connect the sockets
      http::SocketProxy::create(ptrClient, ptrServer);
   }
   // normal response, write and close (handle redirects if necessary)
   else
   {   
      // re-write location headers if necessary
      const char * const kLocation = "Location";
      const char * const kRefresh = "Refresh";
      std::string location = response.headerValue(kLocation);
      std::string refresh = response.headerValue(kRefresh);
      if (!location.empty() || !refresh.empty())
      {
         // make a copy of the response to rewrite the headers into
         http::Response redirectResponse;
         redirectResponse.assign(response);

         // handle Location
         if (!location.empty())
         {
            rewriteLocalhostAddressHeader(kLocation,
                                          ptrConnection->request(),
                                          port,
                                          baseAddress,
                                          &redirectResponse);
         }

         // handle Refresh
         if (!refresh.empty())
         {
            rewriteLocalhostAddressHeader(kRefresh,
                                          ptrConnection->request(),
                                          port,
                                          baseAddress,
                                          &redirectResponse);
         }

         // write the copy
         ptrConnection->writeResponse(redirectResponse);
      }
      else
      {
         // fixup bad SparkUI URLs in responses (they use paths hard
         // coded to the root "/" and we are proxying them behind
         // a "/p/<port>/" URL)
         if (isSparkUIResponse(response))
         {         
            sendSparkUIResponse(response, ptrConnection);
         }
         else
         {
            ptrConnection->writeResponse(response);
         }
      }
   }
}

void handleLocalhostError(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      const Error& error)
{
   // if this request required a session then return a standard 503
   if (http::isConnectionUnavailableError(error) &&
       requiresSession(ptrConnection->request()))
   {
      http::Response& response = ptrConnection->response();
      response.setStatusCode(http::status::ServiceUnavailable);
      ptrConnection->writeResponse();
   }
   else
   {
      ptrConnection->writeError(error);
   }
}

void logIfNotConnectionTerminated(const Error& error,
                                  const http::Request& request)
{
   if (!http::isConnectionTerminatedError(error))
   {
      Error logError(error);
      logError.addProperty("request-uri", request.uri());
      LOG_ERROR(logError);
   }
}

void handleContentError(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      const r_util::SessionContext& context,
      const Error& error)
{   
   // if there was a launch pending then remove it
   sessionManager().removePendingLaunch(context);

   // check for authentication error
   if (server::isAuthenticationError(error))
   {
      http::Response& response = ptrConnection->response();
      response.setError(http::status::Unauthorized, "Unauthorized");
      ptrConnection->writeResponse();
      return;
   }

   if (server::isSessionUnavailableError(error) ||
       server::isInvalidSessionScopeError(error))
   {
      http::Response& response = ptrConnection->response();
      if (server::isInvalidSessionScopeError(error))
      {
         unsigned state = safe_convert::stringTo(error.getProperty("state"), 0);
         if (static_cast<r_util::SessionScopeState>(state) ==
             r_util::ScopeMissingProject)
            response.setError(http::status::NotFound, "Project not found");
         else
            response.setStatusCode(http::status::ServiceUnavailable);
      }
      else
      {
         response.setStatusCode(http::status::ServiceUnavailable);
      }
      ptrConnection->writeResponse();
      return;
   }

   // log if not connection terminated
   logIfNotConnectionTerminated(error, ptrConnection->request());

   // handle connection unavailable with sign out if session launches
   // require authentication, otherwise just return service unavailable
   if (http::isConnectionUnavailableError(error))
   {
      // write bad gateway
      http::Response& response = ptrConnection->response();
      response.setStatusCode(http::status::BadGateway);

      ptrConnection->writeResponse();
   }
   // otherwise just forward the error
   else
   {
      ptrConnection->writeError(error);
   }
}

void handleRpcError(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      const r_util::SessionContext& context,
      const Error& error)
{
   // if there was a launch pending then remove it
   sessionManager().removePendingLaunch(context);

   // check for authentication error
   if (server::isAuthenticationError(error))
   {
      json::setJsonRpcError(json::errc::Unauthorized,
                            &(ptrConnection->response()));
      ptrConnection->writeResponse();
      return;
   }

   if (server::isSessionUnavailableError(error))
   {
      http::Response& response = ptrConnection->response();
      response.setStatusCode(http::status::ServiceUnavailable);
      ptrConnection->writeResponse();
      return;
   }

   if (server::isInvalidSessionScopeError(error))
   {
      // prepare client info
      json::Object clJson;
      clJson["scope_path"] = r_util::urlPathForSessionScope(context.scope);
      clJson["scope_state"] = safe_convert::numberToString(
               error.getProperty("state"));
      clJson["project"] = context.scope.project();
      clJson["id"] = context.scope.id();
      json::JsonRpcResponse jsonRpcResponse ;
      jsonRpcResponse.setError(json::errc::InvalidSession, clJson);
      json::setJsonRpcResponse(jsonRpcResponse, &(ptrConnection->response()));
      ptrConnection->writeResponse();
      return;
   }

   // log if not connection terminated
   logIfNotConnectionTerminated(error, ptrConnection->request());

   // distinguish between connection and other error types
   if (http::isConnectionUnavailableError(error))
   {
      json::setJsonRpcError(json::errc::ConnectionError,
                            &(ptrConnection->response()));
   }
   else
   {
      json::setJsonRpcError(json::errc::TransmissionError,
                           &(ptrConnection->response())) ;
   }

   // write the response
   ptrConnection->writeResponse();
}

void handleEventsError(
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      const r_util::SessionContext& context,
      const Error& error)
{
   // NOTE: events requests don't initiate session launches so
   // we don't call removePendingLaunch here

   // distinguish connection error as (expected) "Unavailable" error state
   if (http::isConnectionUnavailableError(error))
   {
      // if this request required a session then return a standard 503
      if (requiresSession(ptrConnection->request()))
      {
         http::Response& response = ptrConnection->response();
         response.setStatusCode(http::status::ServiceUnavailable);
      }
      else
      {
         json::setJsonRpcError(json::errc::Unavailable,
                              &(ptrConnection->response()));
      }
   }
   else if (server::isInvalidSessionScopeError(error))
   {
      json::setJsonRpcError(json::errc::Unavailable,
                           &(ptrConnection->response()));
   }
   else
   {
      // log if not connection terminated
      logIfNotConnectionTerminated(error, ptrConnection->request());

      json::setJsonRpcError(json::errc::TransmissionError,
                           &(ptrConnection->response())) ;
   }

   // write the response
   ptrConnection->writeResponse();
}

Error userIdForUsername(const std::string& username, UidType* pUID)
{
   static core::thread::ThreadsafeMap<std::string, UidType> cache;

   if (cache.contains(username))
   {
      *pUID = cache.get(username);
   }
   else
   {
      core::system::user::User user;
      Error error = core::system::user::userFromUsername(username, &user);
      if (error)
         return error;

      *pUID = user.userId;
      cache.set(username, *pUID);
   }

   return Success();
}

typedef std::map<std::string, spawner::SessionEndpoint> EndpointCache;
typedef std::queue<std::string> KeyQueue;
EndpointCache s_endpointCache;
KeyQueue s_keyQueue;
boost::mutex s_mutex;

bool getCachedSessionEndpoint(const std::string& sessionId,
                              const std::string& username,
                              spawner::SessionEndpoint* pOutEndpoint)
{
   EndpointCache::iterator iter;
   LOCK_MUTEX(s_mutex)
   {
     iter = s_endpointCache.find(sessionId + "." + username);
     if (iter == s_endpointCache.end())
        return false;
   }
   END_LOCK_MUTEX

   *pOutEndpoint = iter->second;
   return true;
}

void cacheSessionEndpoint(const std::string& sessionId,
                          const std::string& username,
                          const spawner::SessionEndpoint& endpoint)
{
   LOCK_MUTEX(s_mutex)
   {
      if (s_endpointCache.size() >= 1000)
      {
         // the cache has reached maximum size
         // remove the oldest key from the cache
         std::string expiredKey = s_keyQueue.front();
         s_keyQueue.pop();

         s_endpointCache.erase(expiredKey);
      }

      s_endpointCache[sessionId + "." + username] = endpoint;
   }
   END_LOCK_MUTEX
}

void handleSpawnerProxyResponse(const boost::shared_ptr<http::AsyncConnection>& ptrConnection,
                                const r_util::SessionContext& context,
                                const http::Response& response,
                                const std::string& sessionId,
                                const spawner::SessionEndpoint& endpoint)
{
   // cache the endpoint for this particular session so future requests
   // can be proxied immediately instead of going through the spawner APIs to get the address information
   cacheSessionEndpoint(sessionId, context.username, endpoint);

   // now that the endpoint is cached, actually handle the response
   handleProxyResponse(ptrConnection, context, response);
}

struct RequestType
{
   enum
   {
      Rpc,
      Content,
      Events
   };
};

bool handleInvalidSessionExit(int requestType,
                              int exitCode,
                              const r_util::SessionContext& context,
                              const boost::shared_ptr<http::AsyncConnection>& ptrConnection)
{
   if (exitCode == SESSION_EXIT_SCOPE_INVALID_SESSION ||
       exitCode == SESSION_EXIT_SCOPE_INVALID_PROJECT ||
       exitCode == SESSION_EXIT_SCOPE_MISSING_PROJECT)
   {
      switch (requestType)
      {
         case RequestType::Rpc:
         {
            json::Object clJson;
            clJson["scope_path"] = r_util::urlPathForSessionScope(context.scope);
            clJson["scope_state"] = safe_convert::numberToString(
                     exitCode - SESSION_EXIT_CODE_OFFSET);
            clJson["project"] = context.scope.project();
            clJson["id"] = context.scope.id();
            json::JsonRpcResponse jsonRpcResponse ;
            jsonRpcResponse.setError(json::errc::InvalidSession, clJson);
            json::setJsonRpcResponse(jsonRpcResponse, &(ptrConnection->response()));
            break;
         }
         case RequestType::Content:
         {
            if (exitCode == SESSION_EXIT_SCOPE_MISSING_PROJECT)
               ptrConnection->response().setError(http::status::NotFound, "Project not found");
            else
               ptrConnection->response().setStatusCode(http::status::ServiceUnavailable);
            break;
         }
         case RequestType::Events:
         {
            json::setJsonRpcError(json::errc::Unavailable,
                                 &(ptrConnection->response()));
            break;
         }
      }

      sessionManager().removePendingLaunch(context);
      ptrConnection->writeResponse();
      return true;
   }

   return false;
}

void proxyToSpawnerSession(int requestType,
                           const r_util::SessionContext& context,
                           const boost::shared_ptr<http::AsyncConnection>& ptrConnection,
                           const boost::shared_ptr<spawner::SessionEndpoints>& pSessionEndpoints,
                           const std::string& sessionIdentifier,
                           const http::ErrorHandler& errorHandler)

{
   spawner::SessionEndpoint endpoint = pSessionEndpoints->back();
   pSessionEndpoints->pop_back();

   boost::shared_ptr<http::IAsyncClient> pClient(new http::TcpIpAsyncClient(
                                                    ptrConnection->ioService(),
                                                    endpoint.first, endpoint.second));

   // assign request
   pClient->request().assign(ptrConnection->request());

   // add username
   pClient->request().setHeader(kRStudioUserIdentityDisplay, context.username);

   // call request filter if we have one
   if (s_proxyRequestFilter)
      s_proxyRequestFilter(&(pClient->request()));

   // sign the request - will be verified by the session process that the message belongs to the user
   // and that it is reputable
   Error error = spawner::signRequest(pClient->request());
   if (error)
   {
      errorHandler(error);
      return;
   }

   // proxy the request
   pClient->execute(boost::bind(handleSpawnerProxyResponse, ptrConnection, context, _1,
                                sessionIdentifier, endpoint),
    [=](const Error& error)
    {
       // try all endpoints before invoking error handler
       if (pSessionEndpoints->size() != 0)
         proxyToSpawnerSession(requestType, context, ptrConnection, pSessionEndpoints,
                               sessionIdentifier, errorHandler);
       else
          errorHandler(error);
    });
}

// forward decl for proxy method
// reinvoked by startProxyRetryTimer (tight coupling)
// thus the need for forward declaration
void proxyToSpawnerSession(int requestType,
                           const r_util::SessionContext& context,
                           const boost::shared_ptr<http::AsyncConnection>& ptrConnection,
                           const std::string& sessionIdentifier,
                           const http::ErrorHandler& errorHandler,
                           boost::shared_ptr<int> numTries = boost::make_shared<int>(0),
                           const std::string& jobId = std::string());

void startProxyRetryTimer(int requestType,
                          const r_util::SessionContext& context,
                          const boost::shared_ptr<http::AsyncConnection>& ptrConnection,
                          const std::string& sessionIdentifier,
                          const http::ErrorHandler& errorHandler,
                          boost::shared_ptr<int> numTries,
                          const std::string& jobId)
{
   // starts a timer to re-attempted proxying to a sessions' endpoints if preconditions are met
   // job must not be finished

   // ensure that the session job hasn't exited - if so, it is likely due to an invalid session scope
   spawner::getJobState(ptrConnection->ioService(), context.username, jobId,
    [=](const rstudio::spawner::impls::JobPtr& pJob)
    {
       if (!pJob)
       {
          // invalid job returned - simply error out
          errorHandler(systemError(http::status::InternalServerError,
                                   "Invalid job returned", ERROR_LOCATION));
          return;
       }

       if (pJob->status == rstudio::spawner::impls::Job::Status::Finished)
       {
          if (handleInvalidSessionExit(requestType, pJob->exitCode, context, ptrConnection))
             return;

          // job finished but it was not a recoverable error
          errorHandler(systemError(http::status::InternalServerError,
                                   "Unrecoverable session exit", ERROR_LOCATION));
          return;
       }

       // keep retrying to get the session endpoints until max tries
       // double the time out each time we wait (capping out at 25 seconds for a total of approx 50 sec)
       boost::posix_time::milliseconds timeout(50 * std::pow(2, *numTries));
       boost::shared_ptr<boost::asio::deadline_timer> timer =
             boost::make_shared<boost::asio::deadline_timer>(ptrConnection->ioService(), timeout);

       timer->async_wait([=](const boost::system::error_code& error) mutable
       {
          // timer expired - explicitly free it
          // capturing the timer pointer must be done here in order to keep it alive
          // if it were not captured, it would go out of scope and the callback would not
          // fire properly
          timer.reset();

          // attempt to up to max tries
          proxyToSpawnerSession(requestType, context, ptrConnection,
                                sessionIdentifier, errorHandler, numTries, jobId);
       });

    }, errorHandler);
}

void proxyToSpawnerSession(int requestType,
                           const r_util::SessionContext& context,
                           const boost::shared_ptr<http::AsyncConnection>& ptrConnection,
                           const std::string& sessionIdentifier,
                           const http::ErrorHandler& errorHandler,
                           boost::shared_ptr<int> numTries,
                           const std::string& jobId)
{
   // fetch the available endpoints for the session
   spawner::getSessionEndpoints(ptrConnection->ioService(), sessionIdentifier, context.username,
    [=](const spawner::SessionEndpoints& endpoints)
    {
       ++(*numTries);

       if (endpoints.size() == 0)
       {
          if (*numTries == 10)
          {
             errorHandler(Error(server::errc::SessionUnavailableError, ERROR_LOCATION));
             return;
          }

          if (*numTries == 1)
          {
             // no endpoints available for the session - the session has likely not been started
             // launch the session
             sessionManager().launchSession(ptrConnection->ioService(), context, ptrConnection->request(),
              [=](const http::Response& response) mutable
              {
                 // parse the response to get the returned job id
                 json::Value val;
                 if (!json::parse(response.body(), &val))
                 {
                    LOG_ERROR_MESSAGE("Spawner launch returned invalid response: " + response.body());
                    errorHandler(systemError(json::errc::ParamTypeMismatch,
                                             "Invalid launch response", ERROR_LOCATION));
                    return;
                 }

                 if (val.type() != json::ObjectType)
                 {
                    LOG_ERROR_MESSAGE("Spawner launch returned invalid response: " + response.body());
                    errorHandler(systemError(json::errc::ParamTypeMismatch,
                                             "Invalid launch response", ERROR_LOCATION));
                    return;
                 }

                 const json::Object& jobObj = val.get_obj();
                 rstudio::spawner::impls::JobPtr job;

                 Error error = rstudio::spawner::impls::Job::fromJson(jobObj, &job);
                 if (error)
                 {
                    LOG_ERROR_MESSAGE("Spawner launch returned invalid job: " + response.body());
                    errorHandler(systemError(json::errc::ParamTypeMismatch,
                                             "Invalid launch response", ERROR_LOCATION));
                    return;
                 }

                 // continue polling for job's endpoints on a timer
                 startProxyRetryTimer(requestType, context, ptrConnection,
                                      sessionIdentifier, errorHandler, numTries, job->id);
              }, errorHandler);
          }
          else
          {
             // continue polling for job's endpoints on a timer
             startProxyRetryTimer(requestType, context, ptrConnection,
                                  sessionIdentifier, errorHandler, numTries, jobId);
          }
       }
       else
       {
          boost::shared_ptr<spawner::SessionEndpoints> pSessionEndpoints(new spawner::SessionEndpoints());
          *pSessionEndpoints = endpoints;

          // attempt to proxy to the session endpoints (one at a time)
          // failing out if all of them fail
          proxyToSpawnerSession(requestType, context, ptrConnection, pSessionEndpoints,
                                sessionIdentifier, errorHandler);
       }
    }, errorHandler);
}

void proxyRequest(
      int requestType,
      const r_util::SessionContext& context,
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
      const http::ErrorHandler& errorHandler,
      const http::ConnectionRetryProfile& connectionRetryProfile)
{
   // apply optional proxy filter
   if (applyProxyFilter(ptrConnection, context))
      return;

   if (!getServerBoolOption(kSpawnerSessionsEnabled) ||
       ptrConnection->request().uri().find("workspaces") != std::string::npos)
   {
      // launching sessions locally (no Spawner)

      // determine path to user stream
      std::string streamFile = r_util::sessionContextFile(context);
      FilePath streamPath = session::local_streams::streamPath(streamFile);

      // determine the uid for the username (for validation)
      UidType uid;
      boost::optional<UidType> validateUid;
      Error error = userIdForUsername(context.username, &uid);
      if (!error)
      {
         // if the user exists on the system, do uid validation
         validateUid = uid;
      }
      else
      {
         if (error.code() != boost::system::errc::permission_denied)
         {
            // if the error returned was permission_denied then no user was found
            // we consider user not found to be an acceptable error as it should
            // be created later by PAM profiles
            //
            // other errors indicate potential issues enumerating the passwd file
            // so reject access since we cannot verify the identity of the user
            Error permissionError(boost::system::error_code(
                                     boost::system::errc::permission_denied,
                                     boost::system::system_category()),
                                  error,
                                  ERROR_LOCATION);
            errorHandler(permissionError);
            return;
         }
      }

      // create client
      // if the user is available on the system pass in the uid for validation to ensure
      // that we only connect to the socket if it was created by the user
       boost::shared_ptr<http::IAsyncClient> pClient(new http::LocalStreamAsyncClient(
                                                        ptrConnection->ioService(),
                                                        streamPath, false, validateUid));

       // setup retry context
       if (!connectionRetryProfile.empty())
          pClient->setConnectionRetryProfile(connectionRetryProfile);

       // assign request
       pClient->request().assign(ptrConnection->request());

       // add username
       pClient->request().setHeader(kRStudioUserIdentityDisplay,
                                    context.username);       

       // call request filter if we have one
       if (s_proxyRequestFilter)
          s_proxyRequestFilter(&(pClient->request()));

       pClient->execute(boost::bind(handleProxyResponse, ptrConnection, context, _1),
                        errorHandler);
   }
   else
   {
      // launching/routing sessions remotely through the Job Spawner

      // find the job information for the requested session
      std::string project = http::util::urlEncode(context.scope.projectId().asString());
      std::string sessionIdentifier = project + context.scope.id();

      spawner::SessionEndpoint sessionEndpoint;
      if (getCachedSessionEndpoint(sessionIdentifier, context.username, &sessionEndpoint))
      {
         boost::shared_ptr<spawner::SessionEndpoints> pSessionEndpoints(
                  new spawner::SessionEndpoints{sessionEndpoint});

         proxyToSpawnerSession(requestType, context, ptrConnection, pSessionEndpoints, sessionIdentifier,
          [=](const Error& error)
          {
             LOG_WARNING_MESSAGE("Cached endpoint " + sessionEndpoint.first + ":" + sessionEndpoint.second +
                                 " unavailable");

             // could not connect to the cached endpoint
             // involve the spawner APIs and fetch the other available endpoints
             // and attempt to proxy to them
             proxyToSpawnerSession(requestType, context, ptrConnection, sessionIdentifier, errorHandler);
          });
      }
      else
      {
         proxyToSpawnerSession(requestType, context, ptrConnection, sessionIdentifier, errorHandler);
      }
   }
}

// function used to periodically validate that the user is valid (has an
// account on the system and belongs to the required group if specified)
// we used to do this on every request but now do it on client_init and
// get_events. this will introduce less overhead and provide the same
// level of both usability (redirect the user to the login page) and
// and assurance that the user is legit (albeit every 50 seconds rather than
// continuously)  note that this check is placed here mostly to provide good
// feedback to the user that their credentials are no longer valid. the
// user is also validated when they sign in as well as right before
// a session is launched (however the usability factor will be much lower
// if they fail before during session launch since there isn't adequate
// http connection context at that level of the system to return
// json::errc::Unauthorized)
bool validateUser(boost::shared_ptr<http::AsyncConnection> ptrConnection,
                  const std::string& username)
{
   if (server::auth::validateUser(username) && server::activation::allowProductUsage())
   {
       return true;
   }
   else
   {
       json::setJsonRpcError(json::errc::Unauthorized,
                             &(ptrConnection->response()));
       ptrConnection->writeResponse();
       return false;
   }
}

} // anonymous namespace


Error initialize()
{ 
   return session::local_streams::ensureStreamsDir();
}

Error runVerifyInstallationSession()
{
   // get current user
   core::system::user::User user;
   Error error = currentUser(&user);
   if (error)
      return error;

   if (core::system::effectiveUserIsRoot())
   {
      std::ostringstream errorMsg;
      errorMsg << "Currently running as root user. "
               << "This is strongly discouraged, and may indicate user mappings are incorrect."
               << "\nPlease ensure user mappings are correct.";
      return core::systemError(boost::system::errc::permission_denied, errorMsg.str(), ERROR_LOCATION);
   }

   // verify that the program user is the currently running user
   std::string programUser = options().serverUser();
   if (!programUser.empty() &&
       user.username != programUser)
   {
      std::ostringstream errorMsg;
      errorMsg << "Program user " << programUser
               << " specified but running as user " << user.username
               << "\nPlease ensure user mappings are correct.";
      return core::systemError(boost::system::errc::permission_denied, errorMsg.str(), ERROR_LOCATION);
   }

   // verify that the currently executing user is part of an acceptable group
   // we can only do this if we are configured to use the default server user
   // otherwise, administrators can set the user groups to whatever they desire
   if (programUser == "rstudio-server")
   {
      core::system::group::Group group;
      error = core::system::group::groupFromName("rstudio-server", &group);
      if (error)
         return error;

      bool programUserHasCorrectGroup = false;

      if (user.groupId == group.groupId)
         programUserHasCorrectGroup = true;
      else
      {
         BOOST_FOREACH(const std::string& member, group.members)
         {
            if (member == programUser)
            {
               programUserHasCorrectGroup = true;
               break;
            }
         }
      }

      if (!programUserHasCorrectGroup)
      {
         std::ostringstream errorMsg;
         errorMsg << "Program user rstudio-server"
                  << " does not belong to group rstudio-server."
                  << "\nPlease ensure user and group mappings are correct.";
         return core::systemError(boost::system::errc::permission_denied, errorMsg.str(), ERROR_LOCATION);
      }
   }

   // launch verify installation session
   core::system::Options args;
   args.push_back(core::system::Option("--" kVerifyInstallationSessionOption, "1"));
   PidType sessionPid;
   error = server::launchSession(r_util::SessionContext(user.username),
                                 args,
                                 &sessionPid);
   if (error)
      return error;

   // wait for exit
   return core::system::waitForProcessExit(sessionPid);
}

void proxyContentRequest(
      const std::string& username,
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   // get session context
   r_util::SessionContext context;
   if (!sessionContextForRequest(ptrConnection, username, &context))
      return;

   proxyRequest(RequestType::Content,
                context,
                ptrConnection,
                boost::bind(handleContentError, ptrConnection, context, _1),
                sessionRetryProfile(ptrConnection, context));
}

void proxyRpcRequest(
      const std::string& username,
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   // validate the user if this is client_init
   if (boost::algorithm::ends_with(ptrConnection->request().uri(),
                                   "client_init"))
   {
      if (!validateUser(ptrConnection, username))
         return;
   }

   // get session context
   r_util::SessionContext context;
   if (!sessionContextForRequest(ptrConnection, username, &context))
      return;

   proxyRequest(RequestType::Rpc,
                context,
                ptrConnection,
                boost::bind(handleRpcError, ptrConnection, context, _1),
                sessionRetryProfile(ptrConnection, context));
}
   
void proxyEventsRequest(
      const std::string& username,
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   // validate the user
   if (!validateUser(ptrConnection, username))
      return;

   // get session context
   r_util::SessionContext context;
   if (!sessionContextForRequest(ptrConnection, username, &context))
      return;

   proxyRequest(RequestType::Events,
                context,
                ptrConnection,
                boost::bind(handleEventsError, ptrConnection, context, _1),
                http::ConnectionRetryProfile());
}

void proxyLocalhostRequest(
      const std::string& username,
      boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   // get session context
   r_util::SessionContext context;
   if (!sessionContextForRequest(ptrConnection, username, &context))
      return;

   // apply optional proxy filter
   if (applyProxyFilter(ptrConnection, context))
      return;

   // make a copy of the request for forwarding
   http::Request request;
   request.assign(ptrConnection->request());

   // call request filter if we have one
   if (s_proxyRequestFilter)
      s_proxyRequestFilter(&request);

   // extract the port
   boost::regex re("/p/(\\d+)/");
   boost::smatch match;
   if (!regex_utils::search(request.uri(), match, re))
   {
      ptrConnection->response().setNotFoundError(request.uri());
      return;
   }
   std::string port = match[1];

   // strip the port part of the uri
   using namespace boost::algorithm;
   std::string portPath = match[0];
   std::string uri = replace_first_copy(request.uri(), portPath, "/");
   request.setUri(uri);

   // remove headers to be a correctly behaving proxy
   request.removeHeader("Keep-Alive");
   request.removeHeader("Proxy-Authenticate");
   request.removeHeader("Proxy-Authorization");
   request.removeHeader("Trailers");
   // spec says we should drop these but we're not sure if that's
   // true for our use case
   //request.removeHeader("TE");
   //request.removeHeader("Transfer-Encoding");

   // we had trouble with sending jetty accept-encoding of gzip
   // (it returns content w/o a Content-Length which foilis our
   // decoding code)
   request.removeHeader("Accept-Encoding");

   // specify closing of the connection after the request unless this is
   // an attempt to upgrade to websockets
   if (!boost::algorithm::iequals(request.headerValue("Connection"), "Upgrade"))
      request.setHeader("Connection", "close");

   if (!getServerBoolOption(kSpawnerSessionsEnabled))
   {
      // set the host
      request.setHost("localhost:" + port);

      // create async tcp/ip client and assign request
      boost::shared_ptr<http::IAsyncClient> pClient(
         new LocalhostAsyncClient(ptrConnection->ioService(), "localhost", port));
      pClient->request().assign(request);

      // execute request
      pClient->execute(
            boost::bind(handleLocalhostResponse, ptrConnection, pClient, port, "localhost", _1),
            boost::bind(handleLocalhostError, ptrConnection, _1));
   }
   else
   {
      // find the job information for the requested session
      std::string project = http::util::urlEncode(context.scope.projectId().asString());
      std::string sessionIdentifier = project + context.scope.id();

      spawner::SessionEndpoint sessionEndpoint;
      if (getCachedSessionEndpoint(sessionIdentifier, context.username, &sessionEndpoint))
      {
         // set the host
         request.setHost(sessionEndpoint.first + ":" + port);

         // forward this request to the desired port, but to the IP address of the host
         // that is running this particular session
         boost::shared_ptr<spawner::SessionEndpoints> pSessionEndpoints(
                  new spawner::SessionEndpoints{sessionEndpoint});
         boost::shared_ptr<http::IAsyncClient> pClient(
                  new LocalhostAsyncClient(ptrConnection->ioService(), sessionEndpoint.first, port));
         pClient->request().assign(request);

         // execute request
         const std::string& baseAddress= sessionEndpoint.first;
         pClient->execute(
                  boost::bind(handleLocalhostResponse, ptrConnection, pClient, port, baseAddress, _1),
                  boost::bind(handleLocalhostError, ptrConnection, _1));
      }
      else
      {
         LOG_ERROR_MESSAGE("No proxy endpoint available for session id " + sessionIdentifier);
         handleLocalhostError(ptrConnection, systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
      }
   }
}

bool requiresSession(const http::Request& request)
{
   return !request.headerValue(kRStudioSessionRequiredHeader).empty();
}

void setProxyFilter(ProxyFilter filter)
{
   s_proxyFilter = filter;
}

void setProxyRequestFilter(ProxyRequestFilter filter)
{
   s_proxyRequestFilter = filter;
}

void setSessionContextSource(SessionContextSource source)
{
   s_sessionContextSource = source;
}

} // namespace session_proxy
} // namespace server
} // namespace rstudio


