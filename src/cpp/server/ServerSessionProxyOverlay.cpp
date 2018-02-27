/*
 * ServerSessionProxyOverlay.cpp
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

#include <queue>

#include <core/http/AsyncConnection.hpp>
#include <core/SafeConvert.hpp>
#include <core/Thread.hpp>

#include <server/ServerErrorCategory.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerSessionProxy.hpp>

#include <session/SessionConstants.hpp>

#include <spawner/SpawnerClient.hpp>

#include "ServerSpawner.hpp"

using namespace rstudio::core ;

namespace rstudio {
namespace server {
namespace session_proxy {
namespace overlay {

namespace {

typedef std::map<std::string, rstudio::spawner::SessionEndpoint> EndpointCache;
typedef std::queue<std::string> KeyQueue;
EndpointCache s_endpointCache;
KeyQueue s_keyQueue;
boost::mutex s_mutex;

bool getCachedSessionEndpoint(const std::string& sessionId,
                              const std::string& username,
                              rstudio::spawner::SessionEndpoint* pOutEndpoint)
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
                          const rstudio::spawner::SessionEndpoint& endpoint)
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
                                const rstudio::spawner::SessionEndpoint& endpoint)
{
   // cache the endpoint for this particular session so future requests
   // can be proxied immediately instead of going through the spawner APIs to get the address information
   cacheSessionEndpoint(sessionId, context.username, endpoint);

   // now that the endpoint is cached, actually handle the response
   // if there was a launch pending then remove it
   sessionManager().removePendingLaunch(context);

   // write the response
   ptrConnection->writeResponse(response);
}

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
            json::setJsonRpcError(json::errc::Unavailable, &(ptrConnection->response()));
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
                           const boost::shared_ptr<const http::Request>& pRequest,
                           const r_util::SessionContext& context,
                           const boost::shared_ptr<http::AsyncConnection>& ptrConnection,
                           const boost::shared_ptr<rstudio::spawner::SessionEndpoints>& pSessionEndpoints,
                           const std::string& sessionIdentifier,
                           const http::ErrorHandler& errorHandler)

{
   rstudio::spawner::SessionEndpoint endpoint = pSessionEndpoints->back();
   pSessionEndpoints->pop_back();

   boost::shared_ptr<http::IAsyncClient> pClient(new http::TcpIpAsyncClient(
                                                    ptrConnection->ioService(),
                                                    endpoint.first, endpoint.second));

   // assign request
   pClient->request().assign(*pRequest);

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
         proxyToSpawnerSession(requestType, pRequest, context, ptrConnection, pSessionEndpoints,
                               sessionIdentifier, errorHandler);
       else
          errorHandler(error);
    });
}

// forward decl for proxy method
// reinvoked by startProxyRetryTimer (tight coupling)
// thus the need for forward declaration
void proxyToSpawnerSession(int requestType,
                           const boost::shared_ptr<const http::Request>& pRequest,
                           const r_util::SessionContext& context,
                           const boost::shared_ptr<http::AsyncConnection>& ptrConnection,
                           const std::string& sessionIdentifier,
                           const http::ErrorHandler& errorHandler,
                           boost::shared_ptr<int> numTries = boost::make_shared<int>(0),
                           const std::string& jobId = std::string());

void startProxyRetryTimer(int requestType,
                          const boost::shared_ptr<const http::Request>& pRequest,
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
   spawner::spawnerClient()->getJobState(context.username, jobId,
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
          proxyToSpawnerSession(requestType, pRequest, context, ptrConnection,
                                sessionIdentifier, errorHandler, numTries, jobId);
       });

    }, errorHandler);
}

void proxyToSpawnerSession(int requestType,
                           const boost::shared_ptr<const http::Request>& pRequest,
                           const r_util::SessionContext& context,
                           const boost::shared_ptr<http::AsyncConnection>& ptrConnection,
                           const std::string& sessionIdentifier,
                           const http::ErrorHandler& errorHandler,
                           boost::shared_ptr<int> numTries,
                           const std::string& jobId)
{
   // fetch the available endpoints for the session
   spawner::spawnerClient()->getSessionEndpoints(sessionIdentifier, context.username,
    [=](const rstudio::spawner::SessionEndpoints& endpoints)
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
             sessionManager().launchSession(ptrConnection->ioService(), context, *pRequest,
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
                 startProxyRetryTimer(requestType, pRequest, context, ptrConnection,
                                      sessionIdentifier, errorHandler, numTries, job->id);
              }, errorHandler);
          }
          else
          {
             // continue polling for job's endpoints on a timer
             startProxyRetryTimer(requestType, pRequest, context, ptrConnection,
                                  sessionIdentifier, errorHandler, numTries, jobId);
          }
       }
       else
       {
          boost::shared_ptr<rstudio::spawner::SessionEndpoints> pSessionEndpoints(
                   new rstudio::spawner::SessionEndpoints());
          *pSessionEndpoints = endpoints;

          // attempt to proxy to the session endpoints (one at a time)
          // failing out if all of them fail
          proxyToSpawnerSession(requestType, pRequest, context, ptrConnection, pSessionEndpoints,
                                sessionIdentifier, errorHandler);
       }
    }, errorHandler);
}

} // anonymous namespace

bool proxyRequest(
      int requestType,
      const boost::shared_ptr<const http::Request>& pRequest,
      const r_util::SessionContext& context,
      boost::shared_ptr<http::AsyncConnection> ptrConnection,
      const http::ErrorHandler& errorHandler,
      const http::ConnectionRetryProfile& connectionRetryProfile)
{
   if (!getServerBoolOption(kSpawnerSessionsEnabled) ||
       pRequest->uri().find("workspaces") != std::string::npos)
   {
      // not proxying the request
      return false;
   }

   // launching/routing sessions remotely through the Job Spawner

   // find the job information for the requested session
   std::string project = http::util::urlEncode(context.scope.projectId().asString());
   std::string sessionIdentifier = project + context.scope.id();

   rstudio::spawner::SessionEndpoint sessionEndpoint;
   if (getCachedSessionEndpoint(sessionIdentifier, context.username, &sessionEndpoint))
   {
      boost::shared_ptr<rstudio::spawner::SessionEndpoints> pSessionEndpoints(
               new rstudio::spawner::SessionEndpoints{sessionEndpoint});

      proxyToSpawnerSession(requestType, pRequest, context, ptrConnection,
                            pSessionEndpoints, sessionIdentifier,
       [=](const Error& error)
       {
          LOG_WARNING_MESSAGE("Cached endpoint " + sessionEndpoint.first + ":" +
                              sessionEndpoint.second + " unavailable");

          // could not connect to the cached endpoint
          // involve the spawner APIs and fetch the other available endpoints
          // and attempt to proxy to them
          proxyToSpawnerSession(requestType, pRequest, context, ptrConnection,
                                sessionIdentifier, errorHandler);
       });
   }
   else
   {
      proxyToSpawnerSession(requestType, pRequest, context, ptrConnection,
                            sessionIdentifier, errorHandler);
   }

   // overlay has proxied the request
   return true;
}

bool proxyLocalhostRequest(
      http::Request& request,
      const std::string& username,
      const std::string& port,
      const r_util::SessionContext& context,
      boost::shared_ptr<http::AsyncConnection> ptrConnection,
      const LocalhostResponseHandler& responseHandler,
      const http::ErrorHandler& errorHandler)
{
   if (!getServerBoolOption(kSpawnerSessionsEnabled))
   {
      // not proxying the request
      return false;
   }

   // find the job information for the requested session
   std::string project = http::util::urlEncode(context.scope.projectId().asString());
   std::string sessionIdentifier = project + context.scope.id();

   rstudio::spawner::SessionEndpoint sessionEndpoint;
   if (getCachedSessionEndpoint(sessionIdentifier, context.username, &sessionEndpoint))
   {
      // set the host
      request.setHost(sessionEndpoint.first + ":" + port);

      // forward this request to the desired port, but to the IP address of the host
      // that is running this particular session
      boost::shared_ptr<rstudio::spawner::SessionEndpoints> pSessionEndpoints(
               new rstudio::spawner::SessionEndpoints{sessionEndpoint});
      boost::shared_ptr<http::IAsyncClient> pClient(
               new LocalhostAsyncClient(ptrConnection->ioService(), sessionEndpoint.first, port));
      pClient->request().assign(request);

      // execute request
      const std::string& baseAddress= sessionEndpoint.first;
      pClient->execute(boost::bind(responseHandler, _1, baseAddress, pClient), errorHandler);
   }
   else
   {
      LOG_ERROR_MESSAGE("No proxy endpoint available for session id " + sessionIdentifier);
      errorHandler(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
   }

   return true;
}

} // namespace overlay
} // namespace session_proxy
} // namespace server
} // namespace rstudio
