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

void Options::addOverlayOptions(
                           boost::program_options::options_description* pOpt)
{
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
      (kTutorialApiParentNotifyEnabled,
       value<std::string>(&overlayOptions_[kTutorialApiParentNotifyEnabled])
                          ->default_value("0"),
       "tutorial api parent notification enabled")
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
       "session timeout kill (hours)")
      (kLauncherSessionOption,
       value<std::string>(&overlayOptions_[kLauncherSessionOption])
                          ->default_value("0"),
         "launcher session mode")
      (kRServerAddress,
       value<std::string>(&overlayOptions_[kRServerAddress])
                          ->default_value(""),
       "rserver address to connect to for RPCs (used in launcher mode)")
      (kRServerTcpPort,
       value<std::string>(&overlayOptions_[kRServerTcpPort])
                          ->default_value(""),
       "rserver port to connect to for RPCs (used in launcher mode)")
      (kRServerVerifySslCerts,
       value<std::string>(&overlayOptions_[kRServerVerifySslCerts])
                          ->default_value("1"),
       "enforce ssl certificate verification for the rserver address")
      (kCloudFolderEnabled,
       value<std::string>(&overlayOptions_[kCloudFolderEnabled])
                          ->default_value("0"),
       "/cloud folder icon enabled")
      (kSessionProxyEnabled,
       value<std::string>(&overlayOptions_[kSessionProxyEnabled])
                          ->default_value("0"),
       "enables/disables session proxy")
      (kSessionProxyPort,
       value<std::string>(&overlayOptions_[kSessionProxyPort])
                         ->default_value("0"),
       "port for session proxy")
      (kLauncherAvailable,
       value<std::string>(&overlayOptions_[kLauncherAvailable])
                          ->default_value("0"),
       "launcher available")
      (kSessionCollabServer,
       value<std::string>(&overlayOptions_[kSessionCollabServer])
                          ->default_value("0"),
       "collaboration happens over the server");

   // get R versions json (override of R versions file for containers)
   std::string versionsJson = core::system::getenv(kRStudioRVersionsJson);
   core::system::unsetenv(kRStudioRVersionsJson);
   overlayOptions_[kRVersionsJson] = versionsJson;

   // check to see if soft user license limit was reached
   std::string userLicenseSoftLimitReached = core::system::getenv(kRStudioSessionUserLicenseSoftLimitReached);
   core::system::unsetenv(kRStudioSessionUserLicenseSoftLimitReached);
   overlayOptions_[kSessionUserLicenseSoftLimitReached] = userLicenseSoftLimitReached;
}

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
