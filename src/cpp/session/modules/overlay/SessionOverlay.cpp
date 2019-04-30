/*
 * SessionOverlay.cpp
 *
 * Copyright (C) 2009-19 by RStudio, Inc.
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

#include <server_core/DistributedEvents.hpp>
#include <core/Error.hpp>
#include <core/Exec.hpp>
#include <server_core/SocketRpc.hpp>

#include "SessionCollabEdit.hpp"
#include "SessionCollabNotebook.hpp"
#include "MultiSession.hpp"
#include "MultiVersion.hpp"
#include "ProjectUsers.hpp"
#include "ProjectSharing.hpp"
#include "ConsoleAudit.hpp"
#include "TutorialApi.hpp"
#include "JobLauncher.hpp"

#include <session/SessionModuleContext.hpp>
#include <session/SessionServerRpc.hpp>

using namespace rstudio::core ;
using namespace rstudio::server_core;

namespace rstudio {
namespace session {  
namespace modules {
namespace overlay {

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

Error initialize()
{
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
         (modules::job_launcher::initialize)
         (initializeDistributedEvents)
         (server_rpc::initialize);

   return initialize.execute();
}

bool isSuspendable()
{
   return modules::collab::isSuspendable();
}

bool launcherJobsFeatureDisplayed()
{
   return modules::job_launcher::launcherJobsFeatureDisplayed();
}

void streamLauncherOutput(const std::string& jobId,
                          bool listening)
{
   return modules::job_launcher::streamOutput(jobId, listening);
}

int verifyInstallation()
{
   if (!options().getBoolOverlayOption(kLauncherSessionOption))
      return EXIT_SUCCESS;

   // make sure we can connect back to rserver to ensure RPCs will work properly
   json::Value result;
   Error error = server_rpc::invokeServerRpc("/job_launcher_rpc/test", json::Object(), &result);
   if (error)
   {
      LOG_ERROR_MESSAGE("Cannot connect to rserver endpoint");
      LOG_ERROR(error);
      return SESSION_EXIT_INVALID_RPC_CONFIG;
   }

   return EXIT_SUCCESS;
}

void initMonitorClient()
{
}

// NOTE: When adding new overlay methods for RStudio Server Pro, be sure
// to also provide appropriate implementations in SessionDesktopOverlay.cpp
// or Desktop Pro won't link.

} // namespace overlay
} // namespace modules
} // namespace session
} // namespace rstudio
