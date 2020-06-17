/*
 * SessionOptionsOverlay.cpp
 *
 * Copyright (C) 2020 by RStudio, PBC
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

#include <core/system/Environment.hpp>
#include <core/system/Xdg.hpp>

#include <session/SessionOptionsOverlay.hpp>
#include <session/projects/SessionProjectSharing.hpp>

#define kLoadBalancerConfig "load-balancer"

using namespace rstudio::core ;

namespace rstudio {
namespace session {

bool isLoadBalanced()
{
   return core::system::xdg::systemConfigFile(kLoadBalancerConfig).exists();
}

bool Options::validateOverlayOptions(std::string* pErrMsg, std::ostream& osWarnings)
{
   FilePath filebasePath(getOverlayOption(kFilebasePath));
   if (!filebasePath.exists())
   {
      *pErrMsg = "Specified '" kFilebasePath "' file not found (" +
                 filebasePath.getAbsolutePath() + ")";
      return false;
   }

   std::string sharedStoragePath = getOverlayOption(kSharedStoragePath);
   std::string timeoutSessionKill = getOverlayOption(kTimeoutSessionKillOption);

   if (isLoadBalanced() && sharedStoragePath.empty() && timeoutSessionKill != "0")
   {
      osWarnings <<
         "Load balancing and session-timeout-kill-hours are turned on but there is no shared storage path defined. "
         "Session data could be left uncleaned as a result. It is recommended you specify a shared storage path." << std::endl;
   }

   return true;
}

void Options::resolveOverlayOptions()
{
   resolvePath(resourcePath_, &overlayOptions_[kFilebasePath]);

   // additional environment variables that cannot be auto-generated

   // get R versions json (override of R versions file for containers)
   std::string versionsJson = core::system::getenv(kRStudioRVersionsJson);
   core::system::unsetenv(kRStudioRVersionsJson);
   overlayOptions_[kRVersionsJson] = versionsJson;

   // check to see if soft user license limit was reached
   std::string userLicenseSoftLimitReached = core::system::getenv(kRStudioSessionUserLicenseSoftLimitReached);
   core::system::unsetenv(kRStudioSessionUserLicenseSoftLimitReached);
   overlayOptions_[kSessionUserLicenseSoftLimitReached] = userLicenseSoftLimitReached;
}

bool Options::allowOverlay() const
{
   return false;
}

bool Options::supportsDriversLicensing() const
{
   return !allowOverlay();
}

} // namespace session
} // namespace rstudio
