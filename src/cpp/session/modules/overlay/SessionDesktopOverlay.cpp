/*
 * SessionDesktopOverlay.cpp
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

#include "SessionOverlay.hpp"

#include <core/DistributedEvents.hpp>
#include <shared_core/Error.hpp>
#include <core/Exec.hpp>

#include "JobLauncher.hpp"

#include <session/SessionModuleContext.hpp>
#include <session/SessionServerRpc.hpp>


using namespace rstudio::core;

namespace rstudio {
namespace session {  
namespace modules {
namespace overlay {

void deliverDistributedEvent(const DistributedEvent& event)
{
   module_context::events().onDistributedEvent(event);
}

Error initializeDistributedEvents()
{
   Error error = module_context::registerUriHandler("/rpc" kDistributedEventsEndpoint,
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
   ExecBlock initialize;
      initialize.addFunctions()
            (socket_rpc::initialize)
            (modules::job_launcher::initialize)
            (server_rpc::initialize)
            (initializeDistributedEvents);

      return initialize.execute();
   return Success();
}

bool isSuspendable()
{
   return true;
}

bool workbenchJobsFeatureDisplayed()
{
   return modules::job_launcher::workbenchJobsFeatureDisplayed();
}

void streamLauncherOutput(const std::string& jobId, bool listening)
{
   return modules::job_launcher::streamOutput(jobId, listening);
}

int verifyInstallation()
{
   return EXIT_SUCCESS;
}
   
void initMonitorClient(boost::asio::io_service& ioService)
{
}

std::string sessionNode()
{
   return std::string();
}

} // namespace overlay
} // namespace modules
} // namespace session
} // namespace rstudio
