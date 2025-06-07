/*
 * ServerDistributedEvents.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include <signal.h>
#include <sys/types.h>
#include <time.h>

#include <boost/algorithm/string.hpp>
#include <boost/foreach.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>

#include <server/session/ServerSessionManager.hpp>
#include <server/session/ServerSessionProxy.hpp>
#include <server/session/ServerSessionRpc.hpp>

#include <core/r_util/RSessionContext.hpp>
#include <core/http/HeaderCookieConstantsOverlay.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/PosixChildProcess.hpp>
#include <core/system/User.hpp>

#include <server_core/http/SecureCookie.hpp>
#include <server_core/sessions/SessionLocalStreams.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>
#include <server_core/sessions/SessionEvents.hpp>

#include <session/SessionWorkspaces.hpp>

#include "load_balancer/Common.hpp"
#include "load_balancer/NodeBroadcaster.hpp"
#include "load_balancer/LoadBalancer.hpp"

#include "ServerActivation.hpp"
#include "ServerDistributedEvents.hpp"
#include "ServerJobLauncher.hpp"

#include "workspaces/Workspaces.hpp"

#define kDistributedEventsPath  kLoadBalancerPath kDistributedEventsEndpoint

using namespace rstudio::core;
using namespace rstudio::server_core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace distributed_events {

RSTUDIO_BOOST_SIGNAL<void (const core::DistributedEvent&)> onServerDistributedEvent;

void addServerDistributedEventHandler(core::DistributedEventSyncHandler handler)
{
   onServerDistributedEvent.connect(handler);
}

namespace {

std::string s_sharedSecret;

void handleResponse(const http::Response& response)
{
   // we don't currently take any action on responses from distributed session
   // events
}

void handleError(const Error& error, const std::string& desc, const std::string& requestInfo)
{
   // log if this wasn't a connection terminated error
   if (!http::isConnectionTerminatedError(error))
   {
      Error sessionError = error;
      sessionError.addProperty("description", desc);
      sessionError.addProperty("requestInfo", requestInfo);
      LOG_ERROR(sessionError);
   }
}

// For multi-session session streams stored like: /var/run/rstudio-server/rstudio-session/<projectId>/{<sessionId>.pid,<sessionId>}
bool isProjectPidMulti(const core::FilePath& pidFile, const std::string& projectId)
{
   return pidFile.getParent().getFilename() == projectId;
}

// For single-session session streams stored  /var/run/rstudio-server/rstudio-session/{<username>-d.pid,<username>-d,<username>-d.ctx}
bool isProjectPidSingle(const core::FilePath& pidFile, const std::string& projectId)
{
   FilePath ctxFile(pidFile.getParent().completeChildPath(pidFile.getStem() + ".ctx"));
   std::string ctxString;
   if (!ctxFile.exists())
      return false;
   Error err = core::readStringFromFile(ctxFile, &ctxString);
   if (!err)
   {
      size_t colonPos = ctxString.find_first_of(':');
      if (colonPos != std::string::npos)
         return ctxString.substr(0, colonPos) == projectId;
      else
         LOG_ERROR(Error(boost::system::errc::invalid_argument, "Invalid format for stream .ctx file: " + ctxFile.getAbsolutePath(), ERROR_LOCATION));
   }
   else
      LOG_ERROR(err);
   return false;
}

std::string getSessionIdFromStreamOrPidPath(const FilePath& path)
{
   if (getServerBoolOption(kServerMultiSession))
      return path.getStem();

   FilePath ctxFile(path.getParent().completeChildPath(path.getStem() + ".ctx"));
   std::string ctxString;
   Error err = core::readStringFromFile(ctxFile, &ctxString);
   if (!err)
   {
      size_t colonPos = ctxString.find_first_of(':');
      if (colonPos != std::string::npos)
         return ctxString.substr(colonPos+1);
   }
   return std::string();
}

bool isSessionPid(const core::FilePath& pidFile, const std::string& sessionId)
{
   std::string pidSessionId = getSessionIdFromStreamOrPidPath(pidFile);
   return (pidSessionId == sessionId) || (boost::ends_with(sessionId, pidSessionId));
}

bool accumulateStreams(const core::FilePath& filePath,
                       boost::function<bool(const core::FilePath&)> validator,
                       std::vector<FilePath>* pStreamPaths)
{
   if (!filePath.isDirectory() && filePath.getExtensionLowerCase() == ".pid")
   {
      if (validator(filePath))
      {
         FilePath streamFile(filePath.getParent().completeChildPath(filePath.getStem()));
         if (streamFile.exists())
            pStreamPaths->push_back(streamFile);
      }
   }
   return true;
}

Error getSingleSessionStreamPidFiles(const FilePath& sessionsDir,
                                     boost::function<bool(const core::FilePath&)> validator,
                                     std::vector<FilePath>* pStreamPaths)
{
   std::vector<FilePath> dirPaths;
   Error error = sessionsDir.getChildren(dirPaths);
   if (error)
      return error;
   for (FilePath filePath : dirPaths)
   {
      if (!filePath.isDirectory() && filePath.getExtensionLowerCase() == ".pid")
      {
         if (validator(filePath))
         {
            FilePath streamFile(filePath.getParent().completeChildPath(filePath.getStem()));
            if (streamFile.exists())
               pStreamPaths->push_back(streamFile);
         }
      }
   }
   return Success();
}


void handleSessionRpcResponse(const http::Response& response)
{
   // do nothing, success!
}

void handleSessionRpcError(const Error& error)
{
   // simply log the error if we couldn't perform the session operation
   // this will not make it back to the UI since this call
   // was fire-and-forget
   LOG_ERROR(error);
}

Error killSessions(pid_t pid)
{
   std::vector<core::system::ProcessInfo> children;
   Error error = core::system::getChildProcesses(pid, &children, false);
   if (error)
      return error;

   auto killFunc = [=]()
   {
      // note: we may only call async signal-safe methods here
      // since we are running in a child process which may be holding a mutex

      int err = 0;

      // kill all of the children
      for (size_t i = 0; i < children.size(); ++i)
      {
         const core::system::ProcessInfo& info = children.at(i);

         if (::kill(info.pid, SIGKILL) == -1)
         {
            if (errno != ESRCH)
               err = errno;
         }
      }

      // then kill the session itself
      if (::kill(pid, SIGKILL) == -1)
      {
         if (errno != ESRCH)
            err = errno;
      }

      return err;
   };

   return core::system::forkAndRunPrivileged(killFunc);
}

// Sends the event to any running rworkspaces process on this rserver
Error handleWorkspacesEvent(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                            const json::Object& requestObj)
{
   json::Object data;
   int eventType = 0;

   // get distributed event properties
   Error error = json::readObject(requestObj,
                                  kDistEvtEventData, data,
                                  kDistEvtEventType, eventType);

   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   // get distributed event properties
   using namespace server_core::sessions;

   SessionStatusEvent statusEvent;
   error = SessionStatusEvent::fromJson(data, &statusEvent);
   if (error)
   {
      error.addProperty("description", "SessionStatusEvent.fromJson failed");
      LOG_ERROR(error);
      return error;
   }

   if (statusEvent.sessionId == kWorkspacesId)
   {
      LOG_DEBUG_MESSAGE("Received event: rworkspaces started on this node: " + pConnection->request().debugInfoFinal());
      return Success();
   }

   // get the system username of the user that initiated the request
   core::system::User user;
   error = core::system::getUserFromUsername(statusEvent.username, user);
   if (error)
   {
      // if we can't get the user details, we can't reliably connect
      // to the workspaces project
      LOG_ERROR(error);
      return error;
   }

   const std::string systemUsername = user.getUsername();

   r_util::SessionContext context = session::workspaces::workspacesSessionContext(systemUsername);

   // determine path to user stream for rworkspaces
   std::string streamFile = r_util::sessionContextFile(context);
   FilePath streamPath = server_core::sessions::local_streams::streamPath(streamFile);

   if (streamPath.exists())
   {
      if (eventType == DistEvtSessionStatusChanged)
      {
         json::Array params;
         params.push_back(data);

         LOG_DEBUG_MESSAGE("Sending session status event to rworkspaces: " + data.writeFormatted() + " for: " + pConnection->request().debugInfo());

         // send the session status event to rworkspaces
         server::workspaces::sendMethodToWorkspaces(
                  pConnection->ioContext(),
                  systemUsername,
                  kWorkspacesSessionStatusEventMethod,
                  params,
                  boost::bind(handleSessionRpcResponse, _1),
                  boost::bind(handleSessionRpcError, _1));
      }
      else
         LOG_DEBUG_MESSAGE("Unrecognized event type in handleWorkspacesEvent for: " + pConnection->request().debugInfoFinal());
   }
   else
      LOG_DEBUG_MESSAGE("Received distributed session status event: " + data.writeFormatted() + " - no rworkspaces for user: " + systemUsername + " for: " +
                        pConnection->request().debugInfoFinal());

   return Success();
}

pid_t findSessionPid(const std::string& session, const std::string& systemUsername)
{
   if (getServerBoolOption(kServerMultiSession))
      return server_core::sessions::findSessionPid(session, systemUsername);
   else
      return server_core::sessions::readSingleSessionPid(systemUsername);
}


// Sends an operation that originated in rworkspaces (e.g. suspend or quit) to any session referenced by the session ids in the event
Error forwardWorkspacesOp(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                          const json::Object& requestObj)
{
   json::Object data;
   std::string username;
   std::string sessionIds;
   int eventType = 0;

   // read properties from the request json that we need
   Error error = json::readObject(requestObj,
                                  kDistEvtEventData, data,
                                  kDistEvtEventType, eventType);

   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   // read properties from the data within json that we need
   error = json::readObject(data,
                            "username", username,
                            "sessionIds", sessionIds);

   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   // get the system username of the user that initiated the request
   core::system::User user;
   error = core::system::getUserFromUsername(username, user);
   if (error)
   {
      // if we can't get the user details, we can't reliably connect
      // to the workspaces project
      LOG_ERROR(error);
      return error;
   }
   std::string systemUsername = user.getUsername();

   // currently, there is no locally running workspaces executable on each machine
   // workspaces requests are proxied through a singular node
   // perform the desired operation ourselves
   std::vector<std::string> sessions;
   boost::algorithm::split(sessions, sessionIds, boost::is_any_of(","));
   BOOST_FOREACH(const std::string& session, sessions)
   {
      pid_t pid = findSessionPid(session, systemUsername);

      if (pid > 0)
      {
         if (eventType == DistEvtShutdownSessions)
         {
            // no next-project param
            json::Array params;
            params.push_back(json::Value(""));

            // send abort method asynchronously
            server_core::sessions::sendMethodToSession(
                     pConnection->ioContext(),
                     username,
                     "abort",
                     params,
                     pid,
                     boost::bind(handleSessionRpcResponse, _1),
                     boost::bind(handleSessionRpcError, _1));
         }
         else if (eventType == DistEvtKillSessions)
         {
            // elevate to root so we can kill other users' processes
            error = killSessions(pid);
            if (error)
            {
               std::string message = "Could not obtain root privileges to terminate "
                                     "processes from workspace request for user " + username;
               LOG_WARNING_MESSAGE(message);
            }
         }
         else if (eventType == DistEvtSuspendSessions)
         {
            json::Array params;
            params.push_back(json::Value(true));

            // send suspend method asynchronously
            server_core::sessions::sendMethodToSession(
                     pConnection->ioContext(),
                     username,
                     "suspend_session",
                     params,
                     pid,
                     boost::bind(handleSessionRpcResponse, _1),
                     boost::bind(handleSessionRpcError, _1));
         }
      }
   }

   return Success();
}

Error proxyServerEventRequest(const json::Object& requestObj)
{
   json::Object eventData;
   std::string eventOrigin;
   int eventType = 0;

   // read event data
   Error error = json::readObject(requestObj,
                                  kDistEvtEventType, eventType,
                                  kDistEvtEventData, eventData,
                                  kDistEvtOrigin,    eventOrigin);

   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   DistributedEvent event(static_cast<DistEvtType>(eventType), eventData, eventOrigin);

   // deliver this distributed event to any registered listener
   onServerDistributedEvent(event);

   return Success();
}

bool isSessionJob(const rstudio::job_launcher::impls::JobPtr& pJob,
                  const std::string& sessionId)
{
   const std::vector<std::string>& tags = pJob->tags;

   for (const std::string& tag : tags)
   {
      if (boost::ends_with(tag, sessionId))
         return true;
   }

   return false;
}

Error proxyLauncherSessionEvent(boost::shared_ptr<http::AsyncConnection> pConnection,
                                const http::Request& request,
                                const std::string& target,
                                const std::string& targetType,
                                const std::string& originSessionId)
{
   boost::asio::io_context& ioContext = pConnection->ioContext();
   boost::shared_ptr<http::Request> pRequest(new http::Request());
   pRequest->assign(request);
   pRequest->setUri(kDistributedEventsEndpoint);

   // get all jobs that match the specified target tag (project or session id)
   // we do this as the server user to allow us to fetch all jobs, otherwise we would
   // be limited to a particular user's subset
   std::string serverUser = options().serverUser();
   Error error = job_launcher::launcherClient()->getJobs({}, {"Running"}, {target}, serverUser,
    [&ioContext, originSessionId, pRequest](const std::vector<rstudio::job_launcher::impls::JobPtr>& pJobs)
    {
       for (const rstudio::job_launcher::impls::JobPtr& pJob : pJobs)
       {
          // do not send event to the originating session
          if (!originSessionId.empty() && isSessionJob(pJob, originSessionId))
             continue;

          auto onStaleEndpointGiveupHandler = [=]()
          {
             LOG_DEBUG_MESSAGE("Stale endpoint after retry - giving up on proxying a launcher session event");
          };

          auto proxyErrorHandler = [=](const core::Error& proxyError)
          {
             if (proxyError.getCode() == load_balancer::kProxyRejectStatusCode)
             {
                // We proxied this request to another rserver that we thought was on the same node as this session,
                // but it discovered that the session job moved to a different node so we need to clear the session
                // caches and retry just once
                LOG_DEBUG_MESSAGE("Session job not found on expected node - clearing cache and retrying proxy of distributed event");

                std::string sessionId;
                if (job_launcher::getSessionIdFromJob(pJob, &sessionId))
                   job_launcher::removeSessionCaches(sessionId, pJob->user);

                job_launcher::sendJobSessionRequest(*pRequest, pJob, handleSessionRpcResponse,
                                                    handleSessionRpcError, onStaleEndpointGiveupHandler);
             }
             else
                handleSessionRpcError(proxyError);
          };

          auto onStaleEndpointHandler = [=]()
          {
             LOG_DEBUG_MESSAGE("Retrying proxyLauncherSessionEvent - stale cache requires proxying to another node");
             Error staleError = job_launcher::sendJobSessionRequest(*pRequest, pJob, handleSessionRpcResponse,
                                                                    handleSessionRpcError, onStaleEndpointGiveupHandler);
             if (staleError)
                LOG_ERROR(staleError);
          };

          Error error = job_launcher::sendJobSessionRequest(*pRequest,
                                                            pJob,
                                                            handleSessionRpcResponse,
                                                            proxyErrorHandler,
                                                            onStaleEndpointHandler);
          if (error)
             LOG_ERROR(error);
       }
    },
    [=](const Error& error)
    {
       LOG_ERROR(error);
    });

   return error;
}

Error proxySessionEventRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                               const core::http::Request& request,
                               bool fromSelf = false,
                               bool* launcherHandled = nullptr)
{
   boost::asio::io_context& ioContext = pConnection->ioContext();

   // parse the event definition
   json::Value reqVal;
   if (reqVal.parse(request.body()) ||
       !reqVal.isObject())
   {
      return Error(json::errc::ParseError, ERROR_LOCATION);
   }

   // extract event parameters from the session
   const json::Object& req = reqVal.getObject();
   std::string target, targetType, originSessionId;
   Error error = json::readObject(req,
                                  kDistEvtTargetType, targetType,
                                  kDistEvtTarget, target,
                                  kDistEvtOrigin, originSessionId);
   if (error)
      return error;

   // validate target type and create appropriate session stream filter
   boost::function<bool(const core::FilePath&)> validator;

   // Send to any sessions using this project, to allow sessions to find each other for sharing events
   if (targetType == kDistEvtTargetProject)
   {
      validator = boost::bind(getServerBoolOption(kServerMultiSession) ? isProjectPidMulti : isProjectPidSingle, _1, target);
   }
   // Send events targeting a specific session on this node
   else if (targetType == kDistEvtTargetSession)
   {
      validator = boost::bind(isSessionPid, _1, target);
   }
   // Send ops like suspend/quit from workspaces to local sessions on this node
   else if (targetType == kDistEvtTargetWorkspacesOp)
   {
      // Only forward the workspaces op to the sessions if the request is not from the rworkspaces node
      // that originated it. Otherwise the work would be done twice
      if (!fromSelf)
         return forwardWorkspacesOp(pConnection, req);
      else
         return Success();
   }
   // Send events like session status change to any local rworkspaces on this node
   else if (targetType == kDistEvtTargetWorkspacesEvent)
   {
      // send events to all workspaces nodes
      return handleWorkspacesEvent(pConnection, req);
   }
   // Send events listeners on this server for password database, revoked cookies, load balancing, and collab server start/end
   else if (targetType == kDistEvtTargetServer)
   {
      if (!fromSelf || target == kDistEvtTargetSession)
         return proxyServerEventRequest(req);
      else
         return Success();
   }
   else
   {
      LOG_WARNING_MESSAGE("Invalid distributed event target '" + targetType +
                          "'");
      return Error(json::errc::ParamInvalid, ERROR_LOCATION);
   }

   // if job launcher sessions are in use, specifically handle them
   // as the mechanism of communication is completely different
   // than for regular sessions
   if (job_launcher::launcherSessionsEnabled())
   {
      if (launcherHandled)
         *launcherHandled = true;
      return proxyLauncherSessionEvent(pConnection, request, target, targetType, originSessionId);
   }

   // enumerate all the local session streams for either multi (-ds) or single (-d)
   FilePath sessionsDir(core::system::getenv(kSessionTmpDirEnvVar));
   std::vector<FilePath> streamPaths;
   if (getServerBoolOption(kServerMultiSession))
      error = sessionsDir.getChildrenRecursive(boost::bind(accumulateStreams,
                                                           _2, validator, &streamPaths));
   else
      error = getSingleSessionStreamPidFiles(sessionsDir, validator, &streamPaths);

   if (error)
      return error;

   // emit the request into the session
   BOOST_FOREACH(const FilePath& streamPath, streamPaths)
   {
      // don't emit events to the originating session
      if (getSessionIdFromStreamOrPidPath(streamPath) == originSessionId)
         continue;

      // create async client
      boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
       new http::LocalStreamAsyncClient(ioContext, streamPath));

      // assign request (rewrite URI into session space)
      pClient->request().assign(request);
      pClient->request().setUri(kDistributedEventsEndpoint);

      // call request filter if we have one
      pClient->execute(handleResponse, boost::bind(handleError, _1, "session distributed event", request.debugInfo()));
   }

   return Success();
}

void handleSessionEventRequest(
      boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   const core::http::Request* pRequest = &(pConnection->request());

   // compute the checksum we'd expect for this request
   std::string expectedChecksum;
   std::string timestamp = pRequest->headerValue(kEventTimestampHeader);
   Error error = core::http::secure_cookie::hashWithSecureKey(
           pRequest->body() + timestamp, &expectedChecksum);
   if (error)
   {
      LOG_ERROR(error);
      pConnection->writeError(error);
      return;
   }

   // check against the actual checksum in the request
   std::string eventChecksum = pRequest->headerValue(
            kEventChecksumHeader);
   if (eventChecksum != expectedChecksum)
   {
      LOG_WARNING_MESSAGE("Distributed event received with incorrect "
                          "checksum.");
      pConnection->response().setStatusCode(http::status::BadRequest);
      pConnection->writeResponse();
      return;
   }

   // make sure the timestamp isn't more than an hour old -- this prevents
   // replay attacks with old events and ensures every event has a unique
   // checksum
   if (boost::posix_time::from_time_t(
          safe_convert::stringTo<time_t>(timestamp, 0)) +
       boost::posix_time::hours(1) <
       boost::get_system_time())
   {
      LOG_WARNING_MESSAGE("Distributed event received with expired timestamp ("
                          + timestamp + ")");
      pConnection->response().setStatusCode(http::status::BadRequest);
      pConnection->writeResponse();
      return;
   }

   // proxy to our local sessions or job launcher sessions and write the response
   error = proxySessionEventRequest(pConnection, pConnection->request());
   if (error)
   {
      LOG_ERROR(error);
      pConnection->writeError(error);
   }
   else
   {
      pConnection->response().setStatusCode(http::status::Ok);
      pConnection->writeResponse();
   }
}

// this is the endpoint the session calls to distribute events to other sessions
void eventRequestHandler(
          boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // alias request and response
   const http::Request& request = pConnection->request();

   http::Request req;
   req.setMethod("POST");
   req.setUri(kDistributedEventsPath);
   req.setHeader("Accept", "application/json");
   req.setHeader("Connection", "close");
   req.setBody(request.body());

   // broadcast to other sessions on this node
   bool launcherHandled = false;
   Error error = proxySessionEventRequest(pConnection, req, true, &launcherHandled);
   if (error)
   {
      LOG_ERROR(error);
      pConnection->writeError(error);
      return;
   }

   // if load balanced, broadcast to sessions on other nodes, too
   // note that if the event was intended for a launcher session
   // it has already been handled in the call above and thus does
   // not need to be forwarded to other server nodes  
   if (load_balancer::isLoadBalanced() &&
       !launcherHandled)
   {
      // create timestamp and secure checksum for the request
      std::string eventChecksum;
      std::string timestamp = safe_convert::numberToString(::time(NULL));
      Error error = core::http::secure_cookie::hashWithSecureKey(
               request.body() + timestamp, &eventChecksum);
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         // add secure checksum to request and distribute to all nodes
         req.addHeader(kEventChecksumHeader, eventChecksum);
         req.addHeader(kEventTimestampHeader, timestamp);

         // consider: for some types of requests, we could do this more
         // efficiently--e.g. when broadcasting a request to a session we could
         // try the nodes in order and stop when we reach the right one instead
         // of always sending it to every node
         load_balancer::broadcastRequest(pConnection->ioContext(), req,
                                         boost::bind(handleError, _1, "load balancer distributed event", request.debugInfo()));
      }
   }

   // emit empty response (currently there's no need for the session to get
   // acknowledgement of which other sessions an event's been distributed to)
   pConnection->response().setStatusCode(http::status::Ok);
   pConnection->writeResponse();
}

} // anonymous namespace


Error initialize()
{
   // expose endpoint for other servers to call (from load balancer)
   if (load_balancer::isLoadBalanced())
   {
      uri_handlers::add(
         kDistributedEventsPath, handleSessionEventRequest);
   }

   // expose endpoint for session to call
   session_rpc::addHandler(kDistributedEventsEndpoint,
      boost::bind(&eventRequestHandler, _2));

   return Success();
}

} // namespace distributed_events
} // namespace server
} // namespace rstudio
