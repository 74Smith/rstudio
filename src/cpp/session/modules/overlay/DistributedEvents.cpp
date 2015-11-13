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
#include <session/projects/SessionProjects.hpp>

#include "ServerRpc.hpp"
#include "DistributedEvents.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace distributed_events {
namespace {


} // anonymous namespace


core::Error emitDistributedProjectEvent(const DistributedEvent& distEvt)
{
   // function for converting our project path to an ID
   r_util::FilePathToProjectId filePathToProjectId =
               session::filePathToProjectId(options().userScratchPath());

   // construct the event to broadcast
   json::Object event;
   event[kDistEvtTargetType] = kDistEvtTargetProject;
   event[kDistEvtTarget]     = filePathToProjectId(
            projects::projectContext().directory().absolutePath()).asString();
   event[kDistEvtEventType]  = distEvt.type();
   event[kDistEvtEventData]  = distEvt.data();

   // and broadcast it!
   json::Value result;
   return server_rpc::invokeServerRpc(
            kDistributedEventsEndpoint, event, &result);
}


} // namespace distributed_events
} // namespace modules
} // namespace session
} // namespace rstudio
