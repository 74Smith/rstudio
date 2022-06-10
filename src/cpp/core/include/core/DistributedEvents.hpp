/*
 * DistributedEvents.hpp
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

#ifndef CORE_DISTRIBUTED_EVENTS_HPP
#define CORE_DISTRIBUTED_EVENTS_HPP

#include <core/Exec.hpp>
#include <shared_core/json/Json.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/SocketRpc.hpp>

#define kDistributedEventsEndpoint "/distributed_events"
#define kDistEvtSecureCookie "event_secure_cookie"

#define kDistEvtTargetType "target_type"
#define kDistEvtTarget     "target"
#define kDistEvtEventType  "event_type"
#define kDistEvtEventData  "event_data"
#define kDistEvtOrigin     "origin_session"

//
// These represent the ways distributed events are routed from the R server to
// rserver, rsession, and rworkspaces
//
// All sessions that are using this project
#define kDistEvtTargetProject          "project"
// All sessions for the same user
#define kDistEvtTargetSession          "session"
// For one rworkspaces to route suspend/quit/etc messages to a list of session ids
#define kDistEvtTargetWorkspacesOp     "workspaces"
// For the rserver to route session status messages to all rworkspaces
#define kDistEvtTargetWorkspacesEvent  "workspacesEvent"
// For load balancing to distribute to other servers in the cluster
#define kDistEvtTargetServer           "server"

namespace rstudio {
namespace core {

class Error;

} // namespace core

namespace core {

enum DistEvtType
{
   DistEvtUserJoined,
   DistEvtUserLeft,
   DistEvtUserChanged,
   DistEvtFollowStarted,
   DistEvtFollowEnded,
   DistEvtActiveFileChanged,
   DistEvtActiveFileMatched,
   DistEvtCollabStartRequested,
   DistEvtCollabStarted,
   DistEvtCollabEnded,
   DistEvtProjectACLChanged,
   DistEvtFileSaved, 
   DistEvtNotebookChunkOutput,
   DistEvtNotebookConsoleOutput,
   DistEvtShutdownSessions,
   DistEvtKillSessions,
   DistEvtPamPasswordUpdated,
   DistEvtPamPasswordRemoved,
   DistEvtSuspendSessions,
   DistEvtLauncherJobStatusChanged,
   DistEvtLauncherJobOutput,
   DistEvtLauncherJobResourceUtilization,
   DistEvtRevokedCookie,
   DistEvtSyncNamedUsers,
   DistEvtServerCollabStartRequested,
   DistEvtServerCollabStarted,
   DistEvtServerCollabFailed,
   DistEvtServerCollabEndRequested,
   DistEvtServerCollabEnded,
   DistEvtServerNodeUpdate,
   DistEvtSessionStatusChanged,
   DistEvtInitSession
};

class DistributedEvent
{
public:
   DistributedEvent(DistEvtType type, const core::json::Object& data):
      type_(type),
      data_(data)
   {
   }

   DistributedEvent(DistEvtType type, const core::json::Object& data,
                    const std::string& origin):
      type_(type),
      data_(data),
      origin_(origin)
   {
   }

   DistEvtType type() const
   {
      return type_;
   }

   const core::json::Object& data() const
   {
      return data_;
   }

   std::string origin() const
   {
      return origin_;
   }

private:
   DistEvtType type_;
   core::json::Object data_;
   std::string origin_;
};

typedef boost::function<void (const DistributedEvent&,
                              boost::shared_ptr<core::http::AsyncConnection>)>
   DistributedEventAsyncHandler;
typedef boost::function<void (const DistributedEvent&)> DistributedEventSyncHandler;

namespace distributed_events {

// creates a json object from the distributed event
// should only be invoked in cases where you need to construct and
// send the http request yourself, as emitDistributedEvent takes
// care of that for you
void formatEventRequest(const std::string& targetType,
                        const std::string& target,
                        const DistributedEvent& distEvt,
                        json::Object* pObj);

#ifndef _WIN32
// emit (broadcast) a distributed event to local server socket
core::Error emitDistributedEvent(const std::string& targetType,
                                 const std::string& target,
                                 const DistributedEvent& distEvt);

void emitDistributedEventAsync(boost::asio::io_service& ioService,
                               const std::string& targetType,
                               const std::string& target,
                               const DistributedEvent& distEvt,
                               const socket_rpc::RpcResultHandler& onResult,
                               const socket_rpc::RpcErrorHandler& onError);
#endif

// emit a distributed event to a specific server address via TCP
core::Error emitDistributedEvent(const std::string& targetType,
                                 const std::string& target,
                                 const DistributedEvent& distEvt,
                                 const std::string& tcpAddress,
                                 const std::string& port,
                                 bool useSsl,
                                 bool verifySslCerts,
                                 const std::string& baseUri = std::string());

// receives a distributed session event from the server and broadcasts it
// asynchronous mode
core::Error fireDistributedEventAsync(boost::shared_ptr<core::http::AsyncConnection> pConnection);

// receives a distributed session event from the server and broadcasts it
// synchronous mode
core::Error fireDistributedEvent(const core::http::Request& request,
                           core::http::Response* pResponse);

// initialize in asynchronous mode
// pair this with calls to fireDistributedEventAsync
core::Error initializeAsync(DistributedEventAsyncHandler eventHandler);

// initialize in synchronous mode
// pair this with calls to fireDistributedEvent
core::Error initialize(DistributedEventSyncHandler eventHandler);

} // namespace distributed_events
} // namespace core
} // namespace rstudio

#endif // CORE_DISTRIBUTED_EVENTS_HPP


