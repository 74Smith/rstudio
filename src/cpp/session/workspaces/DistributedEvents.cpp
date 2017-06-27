/*
 * DistributedEvents.cpp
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

#include <core/Error.hpp>
#include <core/Exec.hpp>
#include <core/http/LocalStreamBlockingClient.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/r_util/RSessionContext.hpp>
#include <core/system/Environment.hpp>

#include <session/SessionDistributedEvents.hpp>
#include <session/SessionServerRpc.hpp>

#include "DistributedEvents.hpp"
#include "WorkspacesHome.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace workspaces {
namespace distributed_events {

static std::string s_sessionSharedSecret;

Error invokeServerRpc(const std::string& endpoint, const json::Object& request,
                      json::Value *pResult)
{
   // serialize the payload
   std::ostringstream oss;
   core::json::write(request, oss);

   // form the request
   core::http::Request req;
   req.setMethod("POST");
   req.setUri(endpoint);
   req.setHeader("Connection", "close");
   req.setHeader(kServerRpcSecretHeader, s_sessionSharedSecret);
   req.setBody(oss.str());

   core::http::Response resp;
   core::http::sendRequest(FilePath(kServerRpcSocketPath), req, &resp);

   if (resp.statusCode() != core::http::status::Ok)
   {
      LOG_WARNING_MESSAGE("Server RPC failed: " + endpoint +
                          boost::lexical_cast<std::string>(resp.statusCode()) +
                          "\n" + resp.statusMessage());
      return Error(json::errc::ExecutionError, ERROR_LOCATION);
   }
   else if (resp.body().empty())
   {
      // empty value from server doesn't imply failure, just that there's
      // nothing for us to read
      *pResult = json::Value();
      return Success();
   }
   else if (!json::parse(resp.body(), pResult))
   {
      LOG_WARNING_MESSAGE("Received unparseable result from rserver RPC:\n" +
            endpoint + "\n" +
            resp.body());
      return Error(json::errc::ParseError, ERROR_LOCATION);
   }

   return Success();
}

// receives distributed events from the server and broadcasts it to
// the workspaces executable
Error fireDistributedEvent(boost::shared_ptr<http::AsyncConnection> pConnection)
{
   const http::Request& request = pConnection->request();
   http::Response& response = pConnection->response();

   json::Object event;
   json::Value eventVal;

   // parse event value object from the request
   if (!json::parse(request.body(), &eventVal) ||
       eventVal.type() != json::ObjectType)
      return Error(json::errc::ParseError, ERROR_LOCATION);

   // read the event from the object
   int eventType;
   std::string eventOrigin;
   json::Object eventData;
   Error error = json::readObject(eventVal.get_obj(),
                                  kDistEvtEventType, &eventType,
                                  kDistEvtEventData, &eventData,
                                  kDistEvtOrigin,    &eventOrigin);
   if (error)
      return error;

   // handle the event
   home::handleEvent(DistributedEvent(static_cast<DistEvtType>(eventType),
                                      eventData, eventOrigin), pConnection);

   // acknowledge the event
   json::Object result;
   result["suceeded"] = true;
   std::ostringstream oss;
   json::write(result, oss);

   response.setStatusCode(http::status::Ok);
   response.setBody(oss.str());

   return Success();
}

// emit (broadcast) a distributed event to the server process
Error emitDistributedEvent(const std::string& targetType,
                           const std::string& target,
                           const DistributedEvent& distEvt)
{
   // construct the event to broadcast
   json::Object event;
   event[kDistEvtTargetType] = targetType;
   event[kDistEvtTarget]     = kDistEvtTargetWorkspaces;
   event[kDistEvtEventType]  = distEvt.type();
   event[kDistEvtEventData]  = distEvt.data();
   event[kDistEvtOrigin]     = "workspaces";

   // and broadcast it!
   json::Value result;

   return invokeServerRpc(kDistributedEventsEndpoint, event, &result);
}

Error initialize()
{
   // extract shared secret
   s_sessionSharedSecret = core::system::getenv(kServerRpcSecretEnvVar);
   core::system::unsetenv(kServerRpcSecretEnvVar);

   return Success();
}

} // namespace distributed_events
} // namespace workspaces
} // namespace session
} // namespace rstudio
