/*
 * SessionOverlay.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

#include "SessionOverlay.hpp"

#include <core/Error.hpp>

#ifdef RSTUDIO_SERVER

#include <core/DistributedEvents.hpp>
#include <core/Exec.hpp>
#include <core/SocketRpc.hpp>

#include "SessionCollabEdit.hpp"
#include "SessionCollabNotebook.hpp"
#include "MultiSession.hpp"
#include "MultiVersion.hpp"
#include "ProjectUsers.hpp"
#include "ProjectSharing.hpp"
#include "ConsoleAudit.hpp"
#include "TutorialApi.hpp"

#include <session/SessionModuleContext.hpp>

#endif // RSTUDIO_SERVER

using namespace rstudio::core ;

namespace rstudio {
namespace session {  
namespace modules {
namespace overlay {

#ifdef RSTUDIO_SERVER
    
namespace {


} // anonymous namespace

void deliverDistributedEvent(const DistributedEvent& event)
{
   module_context::events().onDistributedEvent(event);
}

Error initializeDistributedEvents()
{
   Error error = module_context::registerUriHandler(kDistributedEventsEndpoint,
                                                    distributed_events::fireDistributedEvent);

   if (error)
      return error;

   error = distributed_events::initialize(deliverDistributedEvent);
   if (error)
      return error;

   return Success();
}

#endif // RSTUDIO_SERVER

Error initialize()
{
#ifdef RSTUDIO_SERVER
   using namespace rstudio::core;

   ExecBlock initialize;
   initialize.addFunctions()
         (modules::collab::initialize)
         (modules::collab::notebook::initialize)
         (modules::multi_session::initialize)
         (modules::multi_version::initialize)
         (socket_rpc::initialize)
         (modules::project_users::initialize)
         (modules::project_sharing::initialize)
         (modules::audit::console::initialize)
         (modules::tutorial_api::initialize)
         (initializeDistributedEvents);

   return initialize.execute();
#else // PRO_DESKTOP
   return Success();
#endif
}

bool isSuspendable()
{
#ifdef RSTUDIO_SERVER
   return modules::collab::isSuspendable();
#else // PRO_DESKTOP
   return true;
#endif
}

} // namespace overlay
} // namespace modules
} // namespace session
} // namespace rstudio
