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

#include <boost/foreach.hpp>

#include <server/ServerUriHandlers.hpp>
#include <server/ServerSessionProxy.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <server/auth/ServerSecureCookie.hpp>

#include <server/ServerSessionManager.hpp>

#include <core/r_util/RSessionContext.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>

#include <session/SessionLocalStreams.hpp>
#include <session/SessionDistributedEvents.hpp>
#include <session/SessionServerRpc.hpp>

#include "load_balancer/Common.hpp"
#include "load_balancer/NodeBroadcaster.hpp"
#include "load_balancer/LoadBalancer.hpp"

#include "ServerSessionRpc.hpp"

#define kDistributedEventsPath  kLoadBalancerPath kDistributedEventsEndpoint
#define kEventChecksumHeader    "X-RS-Distributed-Event-Checksum"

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
   // log any errors received
   LOG_ERROR(error);
}

bool accumulateStreams(const core::FilePath& filePath,
                       const std::string& projectId,
                       std::vector<FilePath>* pStreamPaths)
{
   if (!filePath.isDirectory() && filePath.extensionLowerCase() == ".pid")
   {
      if (filePath.parent().filename() == projectId)
      {
         FilePath streamFile(filePath.parent().childPath(filePath.stem()));
         if (streamFile.exists())
            pStreamPaths->push_back(streamFile);
      }
   }
   return true;
}

void proxySessionEventRequest(
      boost::shared_ptr<core::http::AsyncConnection> pConnection,
      const core::http::Request& request)
{
   core::http::Response* pResponse = &(pConnection->response());

  // parse the event definition
   json::Value reqVal;
   if (!json::parse(request.body(), &reqVal) ||
       reqVal.type() != json::ObjectType)
   {
      pResponse->setStatusCode(http::status::BadRequest);
      return;
   }

   // right now we only handle addressing specific project IDs, so pass on
   // other types of session addressing
   json::Object req = reqVal.get_obj();
   json::Object::iterator it =  req.find(kDistEvtTargetType);
   if (it == req.end() || it->second.type() != json::StringType ||
       it->second.get_str() != kDistEvtTargetProject)
   {
      LOG_WARNING_MESSAGE("Unrecognized distributed event target type.");
      return;
   }

   std::string projectId;
   it = req.find(kDistEvtTarget);
   if (it == req.end() || it->second.type() != json::StringType)
   {
      LOG_WARNING_MESSAGE("No distributed event target found.");
      return;
   }
   projectId = it->second.get_str();

   std::string originSessionId;
   it = req.find(kDistEvtOrigin);
   if (it == req.end() || it->second.type() != json::StringType)
   {
      LOG_WARNING_MESSAGE("No distributed event session origin found.");
      return;
   }
   originSessionId = it->second.get_str();

   // enumerate all the local session streams
   FilePath sessionsDir(kSessionLocalStreamsDir);
   std::vector<FilePath> streamPaths;
   Error error = sessionsDir.childrenRecursive(
          boost::bind(accumulateStreams, _2, projectId, &streamPaths));
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // emit the request into the session
   BOOST_FOREACH(const FilePath& streamPath, streamPaths)
   {
      // don't emit events to the originating session
      if (streamPath.stem() == originSessionId)
         continue;

      // create async client
      boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
       new http::LocalStreamAsyncClient(pConnection->ioService(), streamPath));

      // assign request (rewrite URI into session space)
      pClient->request().assign(pConnection->request());
      pClient->request().setUri(kDistributedEventsEndpoint);

      // call request filter if we have one
      pClient->execute(handleResponse, handleError);
   }
}

void handleSessionEventRequest(
      boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   const core::http::Request* pRequest = &(pConnection->request());

   // compute the checksum we'd expect for this request
   std::string expectedChecksum;
   Error error = auth::secure_cookie::hashWithSecureKey(pRequest->body(),
                                                        &expectedChecksum);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // check against the actual checksum in the request
   std::string eventChecksum = pRequest->headerValue(
            kEventChecksumHeader);
   if (eventChecksum != expectedChecksum)
   {
      LOG_WARNING_MESSAGE("Distributed event received with incorrect "
                          "checksum.");
      return;
   }

   proxySessionEventRequest(pConnection, pConnection->request());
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
   proxySessionEventRequest(pConnection, req);

   // if load balanced, broadcast to sessions on other nodes, too
   if (load_balancer::isLoadBalanced())
   {
      // create secure checksum for the request
      std::string eventChecksum;
      Error error = auth::secure_cookie::hashWithSecureKey(request.body(),
                                                           &eventChecksum);
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         // add secure checksum to request and distribute to all nodes
         req.addHeader(kEventChecksumHeader, eventChecksum);
         load_balancer::broadcastRequest(pConnection->ioService(), req,
                                         handleError);
      }
   }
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
