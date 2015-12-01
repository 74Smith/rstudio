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

   // fire to listeners
   module_context::events().onDistributedEvent(
            DistributedEvent(static_cast<DistEvtType>(eventType),
                             eventData, eventOrigin));

   // acknowledge the event
   json::Object result;
   result["suceeded"] = true;
   std::ostringstream oss;
   json::write(result, oss);

   pResponse->setStatusCode(http::status::Ok);
   pResponse->setBody(oss.str());

   return Success();
}

// emit (broadcast) a distributed event
Error emitDistributedEvent(const std::string& targetType,
                           const std::string& target,
                           const DistributedEvent& distEvt)
{
   // construct the event to broadcast
   json::Object event;
   event[kDistEvtTargetType] = targetType;
   event[kDistEvtTarget]     = target;
   event[kDistEvtEventType]  = distEvt.type();
   event[kDistEvtEventData]  = distEvt.data();
   event[kDistEvtOrigin]     = module_context::activeSession().id();

   // and broadcast it!
   json::Value result;

   return server_rpc::invokeServerRpc(
            kDistributedEventsEndpoint, event, &result);
}

} // anonymous namespace

// emit a distributed event to all sessions associated with the current project
Error emitDistributedProjectEvent(const DistributedEvent& distEvt)
{
   // function for converting our project path to an ID
   r_util::FilePathToProjectId filePathToProjectId =
               session::filePathToProjectId(options().userScratchPath(),
                                      FilePath(options().getOverlayOption(
                                                  kSessionSharedStoragePath)));
   std::string projectId = filePathToProjectId(
            module_context::createAliasedPath(
               projects::projectContext().directory())).asString();

   return emitDistributedEvent(kDistEvtTargetProject, projectId, distEvt);
}

// emit a distributed event to a specific session ID
Error emitDistributedSessionEvent(const std::string &sessionId,
                                  const DistributedEvent &distEvt)
{
   return emitDistributedEvent(kDistEvtTargetSession, sessionId, distEvt);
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
