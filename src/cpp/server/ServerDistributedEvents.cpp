/*
 * ServerSessionEvents.hpp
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
#include <server/auth/ServerSecureUriHandler.hpp>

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

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace distributed_events {

namespace {

std::string s_sharedSecret;

void handleResponse(const http::Response& response)
{
   // TODO: this handles responses from sessions that have received distributed
   // events
}

void handleError(const Error& error)
{
   // TODO: this handles errors from sessions that have received distributed
   // events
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
   // TODO: we need to validate the secure cookie here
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
   std::cerr << "got event from " << originSessionId << std::endl;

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

      std::cerr << "firing event to " << streamPath.stem() << std::endl;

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
   LOG_WARNING_MESSAGE("got session event request");
   proxySessionEventRequest(pConnection, pConnection->request());
}

// this is the endpoint the session calls to distribute events to other sessions
void eventRequestHandler(
          boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // alias request and response
   const http::Request& request = pConnection->request();

   // TODO: handle responses
   // http::Response* pResponse = &(pConnection->response());

   // TODO: add secure cookie to request

   http::Request req;
   req.setMethod("POST");
   req.setUri(kDistributedEventsPath);
   req.setHeader("Accept", "application/json");
   req.setHeader("Connection", "close");
   req.setBody(request.body());

   // broadcast to other sessions on this node
   proxySessionEventRequest(pConnection, req);

   if (load_balancer::isLoadBalanced())
   {
      // if load balanced, broadcast to sessions on other nodes, too
      load_balancer::broadcastRequest(pConnection->ioService(), req,
                                      handleError);
   }
}


} // anonymous namespace


Error initialize()
{
   // expose endpoint for other servers to call (from load balancer)
   uri_handlers::add(
      kDistributedEventsPath, handleSessionEventRequest);

   // expose endpoint for session to call
   session_rpc::addHandler(kDistributedEventsEndpoint,
      eventRequestHandler);

   return Success();
}

} // namespace distributed_events
} // namespace server
} // namespace rstudio
