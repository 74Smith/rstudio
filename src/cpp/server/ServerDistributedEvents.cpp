/*
 * ServerDistributedEvents.hpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#include <server/ServerUriHandlers.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <server/auth/ServerSecureCookie.hpp>

#include <server/ServerSessionManager.hpp>

#include <core/r_util/RSessionContext.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/json/JsonRpc.hpp>

#include <session/SessionDistributedEvents.hpp>
#include <session/SessionLocalStreams.hpp>
#include <session/SessionPidToContext.hpp>
#include <session/SessionServerRpc.hpp>
#include <session/SessionWorkspaces.hpp>

#include "load_balancer/Common.hpp"
#include "load_balancer/NodeBroadcaster.hpp"
#include "load_balancer/LoadBalancer.hpp"

#include "ServerSessionRpc.hpp"

#define kDistributedEventsPath  kLoadBalancerPath kDistributedEventsEndpoint
#define kEventChecksumHeader    "X-RS-Distributed-Event-Checksum"
#define kEventTimestampHeader   "X-RS-Distributed-Event-Timestamp"
#define kSessionTmpDir "/tmp/rstudio-rsession"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace distributed_events {

namespace {

std::string s_sharedSecret;

void handleResponse(const http::Response& response)
{
   // we don't currently take any action on responses from distributed session
   // events
}

void handleError(const Error& error)
{
   // log if this wasn't a connection terminated error
   if (!http::isConnectionTerminatedError(error))
      LOG_ERROR(error);
}

bool isProjectPid(const core::FilePath& pidFile, const std::string& projectId)
{
   return pidFile.parent().filename() == projectId;
}

bool isSessionPid(const core::FilePath& pidFile, const std::string& sessionId)
{
   return pidFile.stem() == sessionId;
}

bool accumulateStreams(const core::FilePath& filePath,
                       boost::function<bool(const core::FilePath&)> validator,
                       std::vector<FilePath>* pStreamPaths)
{
   if (!filePath.isDirectory() && filePath.extensionLowerCase() == ".pid")
   {
      if (validator(filePath))
      {
         FilePath streamFile(filePath.parent().childPath(filePath.stem()));
         if (streamFile.exists())
            pStreamPaths->push_back(streamFile);
      }
   }
   return true;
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

void sendMethodToSession(
   boost::shared_ptr<core::http::AsyncConnection> pConnection,
   const std::string& username,
   const std::string& method,
   const json::Array& params,
   pid_t pid)
{
   // build rpc call
   json::Object rpcJson;
   rpcJson["method"] = method;
   rpcJson["params"] = params;
   std::ostringstream ostr;
   json::write(rpcJson, ostr);

   // get the stream path
   std::string pidStr = safe_convert::numberToString<pid_t>(pid);
   FilePath streamPath = session::streamPathForPid(username, pidStr);
   if (streamPath.empty())
   {
      return;
   }

   // send http request asynchronously to the session
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(pConnection->ioService(), streamPath));
   http::Request& sessionRequest = pClient->request();
   sessionRequest.setMethod("POST");
   sessionRequest.setUri("/rpc/" + method);
   sessionRequest.setHeader("Accept", "application/json");
   sessionRequest.setHeader("Connection", "close");
   sessionRequest.setContentType("application/json");
   sessionRequest.setBody(ostr.str());
   pClient->execute(boost::bind(handleSessionRpcResponse, _1),
                    boost::bind(handleSessionRpcError, _1));
}

std::string readPid(const core::FilePath& pidFilePath)
{
   using namespace rstudio::core;

   std::string pid;
   Error error = core::readStringFromFile(pidFilePath, &pid);
   if (error)
      LOG_ERROR(error);

   return boost::algorithm::trim_copy(pid);
}

bool findPidFile(int level,
                 const FilePath& file,
                 const std::string& fileToFind,
                 boost::shared_ptr<FilePath> *pPath)
{
   if (file.filename() == fileToFind)
   {
      (*pPath).reset(new FilePath(file.absolutePath()));
      return false;
   }

   return true;
}

pid_t findSessionPid(const std::string& sessionId,
                     const std::string& username)
{
   boost::shared_ptr<FilePath> filePath;

   FilePath pidDir(std::string(kSessionTmpDir) + "/" + username + "-ds");
   if (pidDir.exists())
   {
      pidDir.childrenRecursive(boost::bind(findPidFile,
                                           _1,
                                           _2,
                                           sessionId + ".pid",
                                           &filePath));

      if (filePath)
      {
         std::string pidStr = readPid(*filePath);
         pid_t pid = safe_convert::stringTo<pid_t>(pidStr, -1);
         return pid;
      }
   }

   return -1;
}

enum DistEvtType
{
   DistEvtShutdownSessions,
   DistEvtKillSessions
};

bool obtainRootPriv()
{
   Error error = system::restorePriv();
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   return true;
}

void dropRootPriv()
{
   // drop root priv if we are not supposed to run as root
   std::string runAsUser = options().serverUser();
   if (!runAsUser.empty())
   {
      Error error = core::system::temporarilyDropPriv(runAsUser);
      if (error)
         LOG_ERROR(error);
   }
}

Error proxyWorkspacesEventRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                                  json::Object& requestObj)
{
   boost::asio::io_service& ioService = pConnection->ioService();
   const core::http::Request& request = pConnection->request();

   json::Object data = requestObj[kDistEvtEventData].get_obj();
   int eventType = requestObj[kDistEvtEventType].get_int();
   std::string username = data["username"].get_str();
   std::string sessionIds = data["sessionIds"].get_str();

   // get the system username of the user that initiated the request
   core::system::user::User user;
   Error error = core::system::user::userFromUsername(username, &user);
   if (error)
   {
      // if we can't get the user details, we can't reliably connect
      // to the workspaces project
      LOG_ERROR(error);
      return error;
   }
   std::string systemUsername = user.username;

   FilePath streamPath = session::workspaces::workspacesLocalStreamPath(systemUsername);
   if (streamPath.exists())
   {
      // create async client
      boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
       new http::LocalStreamAsyncClient(ioService, streamPath));

      // assign request (rewrite URI into session space)
      pClient->request().assign(request);
      pClient->request().setUri(kDistributedEventsEndpoint);

      // call request filter if we have one
      pClient->execute(handleResponse, handleError);
   }
   else
   {
      // in most cases, there is no locally running workspaces executable
      // workspaces requests are proxied through a singular node
      // if that is the case, perform the desired operation ourselves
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
               params.push_back("");

               // send abort method asynchronously
               sendMethodToSession(pConnection,
                                   username,
                                   "abort",
                                   params,
                                   pid);
            }
            else if (eventType == DistEvtKillSessions)
            {
               // elevate to root so we can kill other users' processes
               if (obtainRootPriv())
               {
                  // kill all of the session's child processes
                  error = system::terminateChildProcesses(pid, SIGKILL);
                  if (error)
                  {
                     LOG_ERROR(error);

                     dropRootPriv();
                     continue;
                  }

                  // then kill the session itself
                  if (::kill(pid, SIGKILL) == -1)
                  {
                     LOG_ERROR(systemError(errno, ERROR_LOCATION));

                     dropRootPriv();
                     continue;
                  }

                  dropRootPriv();
               }
               else
               {
                  std::string message = "Could not obtain root privileges to terminate "
                                        "processes from workspace request for user " + username;
                  LOG_WARNING_MESSAGE(message);
               }
            }
         }
      }
   }

   return Success();
}

Error proxySessionEventRequest(boost::shared_ptr<core::http::AsyncConnection> pConnection,
                               const core::http::Request& request)
{
   boost::asio::io_service& ioService = pConnection->ioService();

   // parse the event definition
   json::Value reqVal;
   if (!json::parse(request.body(), &reqVal) ||
       reqVal.type() != json::ObjectType)
   {
      return Error(json::errc::ParseError, ERROR_LOCATION);
   }

   // extract event parameters from the session
   json::Object req = reqVal.get_obj();
   std::string target, targetType, originSessionId;
   Error error = json::readObject(req,
                                  kDistEvtTargetType, &targetType,
                                  kDistEvtTarget, &target,
                                  kDistEvtOrigin, &originSessionId);
   if (error)
      return error;

   // validate target type and create appropriate session stream filter
   boost::function<bool(const core::FilePath&)> validator;
   if (targetType == kDistEvtTargetProject)
   {
      validator = boost::bind(isProjectPid, _1, target);
   }
   else if (targetType == kDistEvtTargetSession)
   {
      validator = boost::bind(isSessionPid, _1, target);
   }
   else if (targetType == kDistEvtTargetWorkspaces)
   {
      // if we are sending an event to workspaces
      // route it to the correct url
      return proxyWorkspacesEventRequest(pConnection, req);
   }
   else
   {
      LOG_WARNING_MESSAGE("Invalid distributed event target '" + targetType +
                          "'");
      return Error(json::errc::ParamInvalid, ERROR_LOCATION);
   }

   // enumerate all the local session streams
   FilePath sessionsDir(kSessionLocalStreamsDir);
   std::vector<FilePath> streamPaths;
   error = sessionsDir.childrenRecursive(boost::bind(
                   accumulateStreams, _2, validator, &streamPaths));
   if (error)
      return error;

   // emit the request into the session
   BOOST_FOREACH(const FilePath& streamPath, streamPaths)
   {
      // don't emit events to the originating session
      if (streamPath.stem() == originSessionId)
         continue;

      // create async client
      boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
       new http::LocalStreamAsyncClient(ioService, streamPath));

      // assign request (rewrite URI into session space)
      pClient->request().assign(request);
      pClient->request().setUri(kDistributedEventsEndpoint);

      // call request filter if we have one
      pClient->execute(handleResponse, handleError);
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
   Error error = auth::secure_cookie::hashWithSecureKey(
           pRequest->body() + timestamp, &expectedChecksum);
   if (error)
   {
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

   // proxy to our local sessions and write the response
   error = proxySessionEventRequest(pConnection, pConnection->request());
   if (error)
   {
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
   Error error = proxySessionEventRequest(pConnection, req);
   if (error)
   {
      pConnection->writeError(error);
      return;
   }

   // if load balanced, broadcast to sessions on other nodes, too
   if (load_balancer::isLoadBalanced())
   {
      // create timestamp and secure checksum for the request
      std::string eventChecksum;
      std::string timestamp = safe_convert::numberToString(::time(NULL));
      Error error = auth::secure_cookie::hashWithSecureKey(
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
         load_balancer::broadcastRequest(pConnection->ioService(), req,
                                         handleError);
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
      eventRequestHandler);

   return Success();
}

} // namespace distributed_events
} // namespace server
} // namespace rstudio
