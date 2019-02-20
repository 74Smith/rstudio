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

#include <boost/algorithm/string.hpp>

#include <core/system/PosixGroup.hpp>
#include <core/ExponentialBackoff.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/ChunkProxy.hpp>
#include <core/collection/LruCache.hpp>
#include <core/SafeConvert.hpp>
#include <core/Thread.hpp>

#include <server_core/http/LocalhostAsyncClient.hpp>

#include <server/launcher/LauncherConstants.hpp>
#include <server/ServerErrorCategory.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerSessionProxy.hpp>

#include <session/SessionConstants.hpp>
#include <session/SessionWorkspaces.hpp>

#include <client/LauncherClient.hpp>

#include "ServerJobLauncher.hpp"
#include "JobLauncherVerification.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace session_proxy {
namespace overlay {

namespace {

const static std::string kQuitSessionEndpoint = std::string("/rpc/") + kQuitSession;
boost::regex s_proxyPortRegex("Session proxy listening on ([\\d]+)");

collection::LruCache<std::string, std::string> s_sessionProxyPortCache(1000);

void redirectToHomePage(const boost::shared_ptr<http::AsyncConnection>& ptrConnection)
{
   std::string homeUrl = session::workspaces::workspacesHomeUrlPath();

   http::Response& response = ptrConnection->response();
   core::json::setJsonRpcRedirectError(Error(core::json::errc::LaunchParametersMissing, ERROR_LOCATION),
                                       homeUrl,
                                       &response);

   ptrConnection->writeResponse();
}

void handleLauncherProxyResponse(const boost::shared_ptr<http::AsyncConnection>& ptrConnection,
                                 const r_util::SessionContext& context,
                                 const http::Response& response,
                                 const std::string& sessionId,
                                 const rstudio::job_launcher::client::SessionEndpoint& endpoint)
{
   // cache the endpoint for this particular session so future requests
   // can be proxied immediately instead of going through the job launcher APIs to get the address information
   job_launcher::cacheSessionEndpoint(sessionId, context.username, endpoint);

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
            rapid_json::Object clJson;
            clJson["scope_path"] = r_util::urlPathForSessionScope(context.scope);
            clJson["scope_state"] = safe_convert::numberToString(
                     exitCode - SESSION_EXIT_CODE_OFFSET);
            clJson["project"] = context.scope.project();
            clJson["id"] = context.scope.id();
            rapid_json::JsonRpcResponse jsonRpcResponse ;
            jsonRpcResponse.setError(core::json::errc::InvalidSession, clJson);
            rapid_json::setJsonRpcResponse(jsonRpcResponse, &(ptrConnection->response()));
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
            rapid_json::setJsonRpcError(core::json::errc::Unavailable, &(ptrConnection->response()));
            break;
         }
      }

      sessionManager().removePendingLaunch(context);
      ptrConnection->writeResponse();
      return true;
   }

   return false;
}

void proxyToLauncherEndpoints(int requestType,
                              const boost::shared_ptr<const http::Request>& pRequest,
                              const r_util::SessionContext& context,
                              const boost::shared_ptr<http::AsyncConnection>& ptrConnection,
                              const boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints>& pSessionEndpoints,
                              const std::string& sessionIdentifier,
                              const http::ErrorHandler& errorHandler)
{
   rstudio::job_launcher::client::SessionEndpoint endpoint = pSessionEndpoints->front();
   pSessionEndpoints->pop_front();

   // construct client with or without a connection timeout depending on server setting
   // the purpose of the connection timeout is to prevent unreachable hosts from stalling
   // connections for lengthy periods of time (as the default connection timeout on most systems is very long)
   boost::shared_ptr<http::IAsyncClient> pClient;
   int connectionTimeout = getServerIntOption(kLauncherSessionsConnectionTimeoutSeconds, 0);
   if (connectionTimeout != 0)
   {
      boost::posix_time::seconds timeoutSeconds(connectionTimeout);
      pClient.reset(new http::TcpIpAsyncClient(ptrConnection->ioService(),
                                               endpoint.first,
                                               endpoint.second,
                                               timeoutSeconds));
   }
   else
   {
      pClient.reset(new http::TcpIpAsyncClient(ptrConnection->ioService(),
                                               endpoint.first,
                                               endpoint.second));
   }

   // assign request
   pClient->request().assign(*pRequest);

   // sign the request - will be verified by the session process that the message belongs to the user
   // and that it is reputable
   Error error = job_launcher::signRequest(pClient->request());
   if (error)
   {
      errorHandler(error);
      return;
   }

   // proxy the request
   boost::shared_ptr<http::ChunkProxy> chunkProxy(new http::ChunkProxy(ptrConnection));
   chunkProxy->proxy(pClient);
   pClient->execute(boost::bind(handleLauncherProxyResponse, ptrConnection, context, _1, sessionIdentifier, endpoint),
   [=](const Error& error)
   {
     // if this was an events request, just fail out silently
     // otherwise, we would attempt to relaunch the session
     // this is generally the correct behavior, but get_events is a long poll,
     // so when a session exits (legitimately) this error callback will be invoked
     if (requestType == RequestType::Events)
        return;

      // try all endpoints before retrying them all again via exponential backoff
      if (pSessionEndpoints->size() != 0)
      {
         proxyToLauncherEndpoints(requestType, pRequest, context, ptrConnection,
                                  pSessionEndpoints, sessionIdentifier, errorHandler);
      }
      else
      {
         errorHandler(error);
      }
   });
}

void proxyToLauncherSession(int requestType,
                            const boost::shared_ptr<const http::Request>& pRequest,
                            const r_util::SessionContext& context,
                            const boost::shared_ptr<http::AsyncConnection>& ptrConnection,
                            const boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints>& pSessionEndpoints,
                            const std::string& sessionIdentifier,
                            const http::ErrorHandler& errorHandler,
                            bool retry = true)

{
   auto proxyEndpoints = [=](const http::ErrorHandler& onError)
   {
      // make a modifiable copy of the passed in session endpoints
      boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints> pEndpoints =
            boost::make_shared<rstudio::job_launcher::client::SessionEndpoints>(*pSessionEndpoints);

      // proxy the request
      proxyToLauncherEndpoints(requestType, pRequest, context, ptrConnection,
                              pEndpoints, sessionIdentifier, onError);
   };

   auto retryProxyEndpoints = [=](ExponentialBackoffPtr pBackoff)
   {
      // proxy the request
      proxyEndpoints(
       [=](const Error& error)
       {
          // this error indicates that connections to all of the session endpoints failed
          // retry them all on an exponential backoff timer
          bool keepTrying = pBackoff->next();
          if (!keepTrying)
          {
             errorHandler(error);
          }
      });
   };

   if (retry)
   {
      ExponentialBackoffPtr exponentialBackoff =
            boost::make_shared<ExponentialBackoff>(ptrConnection->ioService(),
                                                   boost::posix_time::milliseconds(100),
                                                   boost::posix_time::milliseconds(5000),
                                                   retryProxyEndpoints);

      exponentialBackoff->next();
   }
   else
   {
      proxyEndpoints(errorHandler);
   }
}

static boost::mutex s_mutex;
static std::set<std::string> s_quittingSessions;

bool isSessionQuitting(const std::string& sessionIdentifier)
{
   LOCK_MUTEX(s_mutex)
   {
      return s_quittingSessions.count(sessionIdentifier) == 1;
   }
   END_LOCK_MUTEX

   // unnecessary return - silence compile warnings
   return false;
}

void setSessionQuitting(const std::string& sessionIdentifier,
                        bool quitting)
{
   LOCK_MUTEX(s_mutex)
   {
      if (quitting)
         s_quittingSessions.insert(sessionIdentifier);
      else
         s_quittingSessions.erase(sessionIdentifier);
   }
   END_LOCK_MUTEX
}

Error launchSessionJob(const boost::shared_ptr<const http::Request>& pRequest,
                       const r_util::SessionContext& context,
                       const std::string& sessionIdentifier,
                       boost::asio::io_service& ioService,
                       const boost::function<void(rstudio::job_launcher::impls::JobPtr)> onLaunch,
                       const http::ErrorHandler& errorHandler)
{
   return sessionManager().launchSession(ioService, context, *pRequest,
    [=](const http::Response& response) mutable
    {
       // clear the quitting status of the session
       setSessionQuitting(sessionIdentifier, false);

       // parse the response to get the returned job id
       rapid_json::Value val;
       if (!rapid_json::parse(response.body(), &val))
       {
          LOG_ERROR_MESSAGE("Job Launcher launch returned invalid response: " + response.body());

          sessionManager().removePendingLaunch(context);
          errorHandler(systemError(core::json::errc::ParamTypeMismatch,
                                   "Invalid launch response", ERROR_LOCATION));
          return;
       }

       if (val.type() != rapid_json::ObjectType)
       {
          LOG_ERROR_MESSAGE("Job Launcher launch returned invalid response: " + response.body());

          sessionManager().removePendingLaunch(context);
          errorHandler(systemError(core::json::errc::ParamTypeMismatch,
                                   "Invalid launch response", ERROR_LOCATION));
          return;
       }

       const rapid_json::Object& jobObj = val.get_obj();
       rstudio::job_launcher::impls::JobPtr job;

       Error error = rstudio::job_launcher::impls::Job::fromJson(jobObj, &job, false);
       if (error)
       {
          LOG_ERROR_MESSAGE("Job Launcher launch returned invalid job: " + response.body());

          sessionManager().removePendingLaunch(context);
          errorHandler(systemError(core::json::errc::ParamTypeMismatch,
                                   "Invalid launch response", ERROR_LOCATION));
          return;
       }

       onLaunch(job);
   },
   [=](const Error& error)
   {
      // ensure that we remove the pending launch so future requests to this
      // session can attempt to restart it
      sessionManager().removePendingLaunch(context);

      errorHandler(error);
   });
}

void proxyToLauncherSession(int requestType,
                            const boost::shared_ptr<const http::Request>& pRequest,
                            const r_util::SessionContext& context,
                            const boost::shared_ptr<http::AsyncConnection>& ptrConnection,
                            const std::string& sessionIdentifier,
                            const http::ErrorHandler& errorHandler)
{
   boost::shared_ptr<bool> launchedSession = boost::make_shared<bool>(false);
   boost::shared_ptr<std::string> jobId = boost::make_shared<std::string>();

   auto fetchEndpoints = [=](ExponentialBackoffPtr pBackoff)
   {
      auto onSessionEndpoints = [=](const rstudio::job_launcher::client::SessionEndpoints& endpoints)
      {
         bool quitting = isSessionQuitting(sessionIdentifier);

         if (endpoints.size() != 0)
         {
            // if the session is in the process of quitting, we need to wait for it to stop
            // before attempting to proxy further requests to it (as they should start the session anew)
            if (quitting)
            {
               bool keepTrying = pBackoff->next();
               if (!keepTrying)
               {
                  errorHandler(Error(server::errc::SessionUnavailableError, ERROR_LOCATION));
               }

               return;
            }

            boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints> pSessionEndpoints(
                     new rstudio::job_launcher::client::SessionEndpoints());
            *pSessionEndpoints = endpoints;

            // attempt to proxy to the session endpoints (one at a time)
            // failing out if all of them fail
            proxyToLauncherSession(requestType, pRequest, context, ptrConnection, pSessionEndpoints,
                                   sessionIdentifier, errorHandler);
            return;
         }
      };

      auto onSessionEndpointsError = [=](const Error& error)
      {
         if (error.code() != rstudio::job_launcher::client::errc::ObjectNotFound)
         {
            // some unexpected launcher error occurred - bubble it up
            errorHandler(error);
            return;
         }

         if (!*launchedSession)
         {
            auto streamJobStatus = [=](const std::string& jobId)
            {
               // wait for the job to start by streaming its status
               Error error = job_launcher::launcherClient()->getJobStatus(jobId, context.username,
                [=](const std::string& jobStatus, const std::string& /*statusMessage*/)
                {
                   // we simply check that the job has changed status here, because it
                   // can either start running or fail. either way, we handle this
                   // when checking for the job's endpoints
                   if (jobStatus != rstudio::job_launcher::impls::Job::Status::Pending)
                   {
                      // continue checking for job's endpoints on a timer
                      bool keepTrying = pBackoff->next();
                      if (!keepTrying)
                      {
                         errorHandler(Error(server::errc::SessionUnavailableError, ERROR_LOCATION));
                      }

                      // cancel the stream
                      return false;
                   }

                   // keep streaming as we have not gotten a job status transition yet
                   return true;

                }, errorHandler);

                if (error)
                {
                   errorHandler(error);
                   return;
                }
            };

            // check to see if the job has already been created (job in pending or running status)
            // this is possible if the job was created via workspaces or some other call to the new session rpc
            Error error = job_launcher::launcherClient()->getSessionJob(sessionIdentifier, context.username, true,
             [=](const rstudio::job_launcher::impls::JobPtr& pJob)
             {
                // session already launched
                *launchedSession = true;
                *jobId = pJob->id;

                streamJobStatus(pJob->id);
             },
             [=](const Error& error)
             {
               if (error.code() == rstudio::job_launcher::client::errc::ObjectNotFound)
               {
                  auto onLaunchError = [=](const Error& error)
                  {
                     if (error.code() == core::json::errc::LaunchParametersMissing)
                     {
                        // missing required launch params - redirect back to the homepage
                        // so the user can properly create their session
                        redirectToHomePage(ptrConnection);
                        return;
                     }

                     errorHandler(error);
                  };

                  // job has not yet been created - create it!
                  Error error = launchSessionJob(pRequest, context, sessionIdentifier,
                                                 ptrConnection->ioService(),
                   [=](const rstudio::job_launcher::impls::JobPtr& pJob) mutable
                   {
                      *launchedSession = true;
                      *jobId = pJob->id;

                      streamJobStatus(pJob->id);

                   }, onLaunchError);

                  if (error)
                  {
                     onLaunchError(error);
                     return;
                  }
               }
               else
               {
                  // some other unexpected Job Launcher error has occurred
                  errorHandler(error);
               }
             });
         }
         else
         {
            // ensure that the session job hasn't exited - if so, it is likely due to an invalid session scope
            Error error = job_launcher::launcherClient()->getJobState(*jobId, {}, context.username,
             [=](const rstudio::job_launcher::impls::JobPtr& pJob)
             {
                if (pJob->status == rstudio::job_launcher::impls::Job::Status::Finished)
                {
                   if (handleInvalidSessionExit(requestType, pJob->exitCode.get(), context, ptrConnection))
                      return;

                   // job finished but it was not a recoverable error
                   errorHandler(systemError(http::status::InternalServerError,
                                            "Unrecoverable session exit", ERROR_LOCATION));
                   return;
                }

                // continue polling for job's endpoints on exponential backoff timer
                bool keepTrying = pBackoff->next();
                if (!keepTrying)
                {
                   errorHandler(Error(server::errc::SessionUnavailableError, ERROR_LOCATION));
                   return;
                }

             }, errorHandler);

            if (error)
            {
               errorHandler(error);
               return;
            }
         }
      };

      // fetch the available endpoints for the session
      Error error = job_launcher::launcherClient()->getSessionEndpoints(sessionIdentifier,
                                                                        kContainerSessionDefaultPort,
                                                                        context.username,
                                                                        onSessionEndpoints,
                                                                        onSessionEndpointsError,
                                                                        true);
      if (error)
      {
         errorHandler(error);
         return;
      }
   };


   ExponentialBackoffPtr exponentialBackoff =
         boost::make_shared<ExponentialBackoff>(ptrConnection->ioService(),
                                                boost::posix_time::milliseconds(50),
                                                boost::posix_time::milliseconds(25000),
                                                fetchEndpoints);

   exponentialBackoff->next();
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
   if (!job_launcher::launcherSessionsEnabled() ||
       pRequest->uri().find("workspaces") != std::string::npos)
   {
      // not proxying the request
      return false;
   }

   // launching/routing sessions remotely through the Job Launcher

   // find the job information for the requested session
   std::string project = http::util::urlEncode(context.scope.projectId().asString());
   std::string sessionIdentifier = project + context.scope.id();

   // if the session is quitting, mark it so we can properly handle retries
   // when proxying requests to the session - there is a race condition where
   // the rsession process is closing down, but the browser is unaware if it has quit yet,
   // so it starts proxying requests to the session that is already running -
   // in this case, we need to wait for the job to quit before continuing to proxy the requests
   if (boost::algorithm::ends_with(pRequest->uri(), kQuitSessionEndpoint))
   {
      setSessionQuitting(sessionIdentifier, true);

      auto onError = [=](const Error& error)
      {
         LOG_ERROR(error);
      };

      Error error = job_launcher::launcherClient()->getSessionJob(sessionIdentifier, context.username, true,
       [=](const rstudio::job_launcher::impls::JobPtr& pJob)
       {
         // wait for the job to quit and update its quitting status
         Error error = job_launcher::launcherClient()->getJobStatus(pJob->id, context.username,
          [=](const std::string& jobStatus, const std::string& /*statusMessage*/)
          {
             if (rstudio::job_launcher::impls::Job::Status::isTerminal(jobStatus))
             {
                setSessionQuitting(sessionIdentifier, false);
                return false;
             }

             // keep streaming until job stops
             return true;

          }, onError);
       }, onError);
   }

   rstudio::job_launcher::client::SessionEndpoint sessionEndpoint;
   if (job_launcher::getCachedSessionEndpoint(sessionIdentifier, context.username, &sessionEndpoint))
   {
      boost::shared_ptr<rstudio::job_launcher::client::SessionEndpoints> pSessionEndpoints(
               new rstudio::job_launcher::client::SessionEndpoints{sessionEndpoint});

      proxyToLauncherSession(requestType, pRequest, context, ptrConnection,
                             pSessionEndpoints, sessionIdentifier,
       [=](const Error& error)
       {
          if (error.code() == boost::system::errc::connection_refused ||
              error.code() == boost::system::errc::timed_out ||
              error.code() == boost::system::errc::host_unreachable)
          {
             // could not connect to the cached endpoint
             // involve the job launcher APIs and fetch the other available endpoints
             // and attempt to proxy to them
             proxyToLauncherSession(requestType, pRequest, context, ptrConnection,
                                    sessionIdentifier, errorHandler);
          }
          else
          {
             // error indicates that we had successfully connected, but something went wrong
             // (like the connection was closed) - in this case, we don't want to reproxy the request
             // but instead invoke the original error handler
             errorHandler(error);
          }
       }, false);
   }
   else
   {
      proxyToLauncherSession(requestType, pRequest, context, ptrConnection,
                            sessionIdentifier, errorHandler);
   }

   // overlay has proxied the request
   return true;
}

Error getSessionProxyPort(
      const std::string& sessionId,
      const std::string& username,
      const boost::function<void(bool, const std::string&)>& onComplete,
      const http::ErrorHandler& errorHandler)
{
   std::string key = sessionId + "." + username;

   // first check to see if the proxy port is in the cache
   std::string proxyPort;
   if (s_sessionProxyPortCache.get(key, &proxyPort))
   {
      onComplete(true, proxyPort);
      return Success();
   }

   // not in the cache - fetch it from the job launcher
   return job_launcher::launcherClient()->getSessionJob(sessionId, username, false,
   [=](const rstudio::job_launcher::impls::JobPtr& pJob)
   {
      bool isContainerized = (pJob->container && !pJob->container.get().image.empty());

      if (isContainerized)
      {
         Error error = job_launcher::launcherClient()->getSessionEndpoints(sessionId, kSessionProxyDefaultPort, username,
          [=](const rstudio::job_launcher::client::SessionEndpoints& endpoints)
          {
             if (endpoints.size() == 0)
             {
                LOG_ERROR_MESSAGE("No exposed port for container session proxy");
                errorHandler(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
                return;
             }

             const std::string& exposedPort = endpoints.front().second;
             s_sessionProxyPortCache.insert(key, exposedPort);

             onComplete(false, exposedPort);

          }, errorHandler);
      }
      else
      {
         boost::shared_ptr<std::string> pOutput(new std::string());

         Error error = job_launcher::launcherClient()->getJobOutput(pJob->id, username,
          [=](const rapid_json::Object& outputJson)
          {
             std::string output;
             Error error = rapid_json::readObject(outputJson, "output", &output);
             if (error)
             {
                LOG_ERROR_MESSAGE("Could not parse output json from job output stream: " +
                                  rapid_json::write(outputJson));
                LOG_ERROR(error);

                errorHandler(systemError(boost::system::errc::protocol_error, ERROR_LOCATION));
                return false;
             }

             (*pOutput) += output;

             boost::smatch matches ;
             if (boost::regex_search(*pOutput, matches, s_proxyPortRegex))
             {
                std::string port = matches[1];
                s_sessionProxyPortCache.insert(key, port);

                onComplete(false, port);
                return false;
             }

             // keep stream going until we get the bind location of the session proxy
             return true;
          }, errorHandler);

         if (error)
         {
            errorHandler(error);
            return;
         }
      }

   }, errorHandler);
}

bool proxyLocalhostRequest(
      http::Request& request,
      const std::string& port,
      const r_util::SessionContext& context,
      boost::shared_ptr<http::AsyncConnection> ptrConnection,
      const LocalhostResponseHandler& responseHandler,
      const http::ErrorHandler& errorHandler)
{
   if (!job_launcher::launcherSessionsEnabled())
   {
      // not proxying the request
      return false;
   }

   // find the job information for the requested session
   std::string project = http::util::urlEncode(context.scope.projectId().asString());
   std::string sessionIdentifier = project + context.scope.id();

   rstudio::job_launcher::client::SessionEndpoint sessionEndpoint;
   if (job_launcher::getCachedSessionEndpoint(sessionIdentifier, context.username, &sessionEndpoint))
   {
      // copy the request over to a new shared_ptr so we can capture it
      boost::shared_ptr<http::Request> pRequest = boost::make_shared<http::Request>();
      pRequest->assign(request);

      // get the port that the session proxy has bound to
      Error error =  getSessionProxyPort(sessionIdentifier, context.username,
       [=](bool fromCache, const std::string& proxyPort)
       {
          // set the host
          pRequest->setHost(sessionEndpoint.first + ":" + proxyPort);

          // set the proxying port so the session proxy knows where to forward the request
          pRequest->setHeader(kRStudioSessionProxyPort, port);

          // forward this request to the desired port, but to the IP address of the host
          // that is running this particular session
         boost::shared_ptr<http::IAsyncClient> pClient(
                   new server_core::http::LocalhostAsyncClient(ptrConnection->ioService(),
                                                               sessionEndpoint.first,
                                                               proxyPort));
          pClient->request().assign(*pRequest);

          http::ErrorHandler onError = errorHandler;

          if (fromCache)
          {
             onError = [=](const Error& error)
             {
                // the port was served from cache - it is possible that it could be stale
                // in case of error, retry the proxy operation after removing the invalid entry
                s_sessionProxyPortCache.remove(sessionIdentifier + "." + context.username);
                proxyLocalhostRequest(*pRequest, port, context, ptrConnection, responseHandler, errorHandler);
             };
          }

          // execute request
          const std::string& baseAddress= sessionEndpoint.first;
          pClient->execute(boost::bind(responseHandler, _1, baseAddress, pClient), onError);
       }, errorHandler);

      if (error)
      {
         errorHandler(error);
         return true;
      }
   }
   else
   {
      LOG_ERROR_MESSAGE("No proxy endpoint available for session id " + sessionIdentifier);
      errorHandler(systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
   }

   return true;
}

Error runVerifyInstallationSession(core::system::user::User& user,
                                   bool* pHandled)
{
   Error error = Success();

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

   // perform launcher diagnostics (if launcher configuration is enabled)
   std::cout << "Checking Job Launcher configuration..." << std::endl;
   bool launcherSessionsEnabled = getServerBoolOption(kLauncherSessionsEnabled);
   bool hasLauncherAddress = !getServerStringOption(kLauncherAddress).empty();
   bool launcherEnabled = launcherSessionsEnabled || hasLauncherAddress;

   if (!launcherEnabled)
   {
      std::cout << "Job Launcher integration not configured" << std::endl;
      *pHandled = false;
      return Success();
   }

   *pHandled = launcherSessionsEnabled;

   // ensure we have a user specified to run launcher commands as
   if (getServerStringOption(kVerifyInstallationUserOption).empty())
   {
      std::cout << "No Job Launcher user specified with option " kVerifyInstallationUserOption
                   " - rerun with --" kVerifyInstallationUserOption " to test Launcher configuration"
                << std::endl;
      return Success();
   }

   if (getServerStringOption(kVerifyInstallationUserOption) == options().serverUser())
   {
      std::cout << "Cannot test Job Launcher configuration when " kVerifyInstallationUserOption
                   " is set to the server user. Rerun with a regular user to test Launcher configuration"
                << std::endl;
      return Success();
   }

   error = verifyJobLauncher();
   if (error)
      return error;

   return Success();
}

} // namespace overlay
} // namespace session_proxy
} // namespace server
} // namespace rstudio
