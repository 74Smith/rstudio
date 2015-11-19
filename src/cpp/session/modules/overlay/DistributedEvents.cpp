/*
 * DistributedEvents.cpp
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

#include <core/Error.hpp>
#include <core/Exec.hpp>
#include <core/r_util/RSessionContext.hpp>

#include <session/SessionScopes.hpp>
#include <session/SessionDistributedEvents.hpp>
#include <session/SessionOptions.hpp>
#include <session/SessionModuleContext.hpp>
#include <session/projects/SessionProjects.hpp>

#include "ServerRpc.hpp"
#include "DistributedEvents.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace distributed_events {
namespace {

// receives a distributed session event from the server and broadcasts it to
// this session
Error fireDistributedEvent(const http::Request& request,
                           http::Response* pResponse)
{
   json::Object event;
   json::Value eventVal;

   // extract event value from the request
   if (!json::parse(request.body(), &eventVal) ||
       eventVal.type() != json::ObjectType)
      return Error(json::errc::ParseError, ERROR_LOCATION);

   pResponse->setStatusCode(http::status::Ok);

   // extract event type (ignore if malformed)
   event = eventVal.get_obj();
   json::Object::iterator it = event.find(kDistEvtEventType);
   if (it == event.end() || it->second.type() != json::IntegerType)
   {
      LOG_WARNING_MESSAGE("Unrecognized distributed event type.");
      return Success();
   }
   DistEvtType type = static_cast<DistEvtType>(it->second.get_int());

   // extract payload (ignore if malformed)
   it = event.find(kDistEvtEventData);
   if (it == event.end() || it->second.type() != json::ObjectType)
   {
      LOG_WARNING_MESSAGE("Distributed event payload has no data.");
      return Success();
   }

   // fire to listeners
   module_context::events().onDistributedEvent(
            DistributedEvent(type, it->second.get_obj()));

   return Success();
}

} // anonymous namespace


// emit (broadcast) a distributed event to other sessions
Error emitDistributedProjectEvent(const DistributedEvent& distEvt)
{
   // function for converting our project path to an ID
   r_util::FilePathToProjectId filePathToProjectId =
               session::filePathToProjectId(options().userScratchPath());

   // construct the event to broadcast
   json::Object event;
   event[kDistEvtTargetType] = kDistEvtTargetProject;
   event[kDistEvtTarget]     = filePathToProjectId(
            module_context::createAliasedPath(
               projects::projectContext().directory())).asString();
   event[kDistEvtEventType]  = distEvt.type();
   event[kDistEvtEventData]  = distEvt.data();
   event[kDistEvtOrigin]     = module_context::activeSession().id();

   // and broadcast it!
   json::Value result;

   return server_rpc::invokeServerRpc(
            kDistributedEventsEndpoint, event, &result);
}

Error initialize()
{
   using namespace rstudio::core;
   using namespace session::module_context;

   ExecBlock initBlock;
   initBlock.addFunctions()
      (bind(registerUriHandler, kDistributedEventsEndpoint,
            fireDistributedEvent));

   return initBlock.execute();
}

} // namespace distributed_events
} // namespace modules
} // namespace session
} // namespace rstudio
