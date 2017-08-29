/*
 * SessionOptionsOverlay.cpp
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

#ifdef RSTUDIO_SERVER 
#include <session/SessionOptionsOverlay.hpp>
#include <session/projects/SessionProjectSharing.hpp>

#define kLoadBalancerConfig "/etc/rstudio/load-balancer"

#else  // PRO_DESKTOP
#include <session/SessionOptions.hpp>
#endif

using namespace rstudio::core ;

namespace rstudio {
namespace session {

void Options::addOverlayOptions(
                           boost::program_options::options_description* pOpt)
{
#ifdef RSTUDIO_SERVER
   using namespace boost::program_options;

   pOpt->add_options()
      (kFilebasePath,
       value<std::string>(&overlayOptions_[kFilebasePath])
                          ->default_value("bin/filebase"),
       "path to filebase (collaborative server) binary")
      (kSharedStoragePath,
       value<std::string>(&overlayOptions_[kSharedStoragePath])
                          ->default_value(""),
       "path to shared storage directory")
      (kTutorialApiEnabled,
       value<std::string>(&overlayOptions_[kTutorialApiEnabled])
                          ->default_value("0"),
       "tutorial api enabled")
      (kTutorialApiClientOrigin,
       value<std::string>(&overlayOptions_[kTutorialApiClientOrigin])
                          ->default_value(""),
       "tutorial api client origin")
      (kNfs4Domain,
       value<std::string>(&overlayOptions_[kNfs4Domain])
                          ->default_value(""),
       "domain for NFSv4 access control lists")
      (kTimeoutSessionKillOption,
       value<std::string>(&overlayOptions_[kTimeoutSessionKillOption])
                          ->default_value("0"),
       "session timeout kill (hours)");
#endif // RSTUDIO_SERVER
}

#ifdef RSTUDIO_SERVER
bool isLoadBalanced()
{
   return FilePath(kLoadBalancerConfig).exists();
}
#endif // RSTUDIO_SERVER

bool Options::validateOverlayOptions(std::string* pErrMsg, std::ostream& osWarnings)
{
#ifdef RSTUDIO_SERVER
   FilePath filebasePath(getOverlayOption(kFilebasePath));
   if (!filebasePath.exists())
   {
      *pErrMsg = "Specified '" kFilebasePath "' file not found (" +
                 filebasePath.absolutePath() + ")";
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
#endif // RSTUDIO_SERVER
   return true;
}

void Options::resolveOverlayOptions()
{
#ifdef RSTUDIO_SERVER
   resolvePath(resourcePath_, &overlayOptions_[kFilebasePath]);
#endif
}

bool Options::allowOverlay() const
{
#ifdef RSTUDIO_SERVER
   return false;
#else // PRO_DESKTOP
   return true;
#endif
}

} // namespace session
} // namespace rstudio
