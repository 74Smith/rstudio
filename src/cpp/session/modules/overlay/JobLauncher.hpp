/*
 * JobLauncher.hpp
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

#ifndef SESSION_JOB_LAUNCHER_HPP
#define SESSION_JOB_LAUNCHER_HPP

#include <string>

namespace rstudio {
namespace core {
   class Error;
}
}
 
namespace rstudio {
namespace session {
namespace modules { 
namespace job_launcher {

// The JobLauncher module contains Gwt RPCs and rs.api.launcher* R APIs related to
// starting, controlling, and viewing ad-hoc launcher jobs.
//
// It communicates with the launcher via RPC calls to the rserver, which in turn
// invokes the job-launcher REST APIs.
//
// Updates from the launcher (job status changes, and job output) are also handled
// in this JobLauncher module. Those updates are streamed from the launcher to
// the rserver, which dispatches the distributed events to the session.

// is the ad-hoc launcher job feature configured to be shown in UI
bool workbenchJobsFeatureDisplayed();

void streamOutput(const std::string& jobId,
                  bool listening);

core::Error initialize();

} // namespace job_launcher
} // namespace modules
} // namespace session
} // namespace rstudio

#endif // SESSION_JOB_LAUNCHER_HPP

