/*
 * JobLauncher.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <server_core/DistributedEvents.hpp>

#include <session/SessionModuleContext.hpp>

#include "JobLauncher.hpp"

using namespace rstudio::core;
using namespace rstudio::server_core;

namespace rstudio {
namespace session {
namespace modules {
namespace job_launcher {

namespace {

void onDistributedEvent(const DistributedEvent& event)
{
   switch (event.type())
   {
      case DistEvtLauncherJobStatusChanged:
         break;

      case DistEvtLauncherJobOutput:
         break;

      case DistEvtLauncherJobResourceUtilization:
         break;

      default:
         break;
   }
}

} // anonymous namespace

Error initialize()
{
   module_context::events().onDistributedEvent.connect(onDistributedEvent);
   return Success();
}

} // namespace job_launcher
} // namespace modules
} // namespace session
} // namespace rstudio
