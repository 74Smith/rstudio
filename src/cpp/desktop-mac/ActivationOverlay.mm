/*
 * ActivationOverlay.mm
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

#import "ActivationOverlay.h"

#include <core/activation/Activation.hpp>
#include <core/Error.hpp>
#include <core/system/Environment.hpp>

#import "Utils.hpp"
#import "LicenseDialogPro.h"
#import "OptionsPro.hpp"
#import "MainFrameController.h"

#import <AppKit/NSApplication.h>

using namespace rstudio;
using namespace rstudio::core;
using namespace rstudio::desktop;

namespace {

const int kWarningWindowDays = 15;
const int kGracePeriodDays = 30;

#define kLicenseTypeLocal              "local"
#define kLicenseTypeRemote             "remote"

void showErrorMsg(const std::string& message)
{
   LOG_ERROR_MESSAGE(message);
   [NSApp activateIgnoringOtherApps: YES];
   utils::showMessageBox(NSCriticalAlertStyle,
                         @"RStudio Pro",
                         [NSString stringWithUTF8String: message.c_str()]);

}

// how often to revalidate local license key
NSTimeInterval localRefreshIntervalSeconds()
{
   const NSTimeInterval kLocalRefreshTimerHours = 0.0; //12.0;
   const NSTimeInterval kLocalRefreshTimerMinutes = 0.0;
   const NSTimeInterval kLocalRefreshTimerSeconds = 10.0;

   return kLocalRefreshTimerHours * 60 * 60 +
          kLocalRefreshTimerMinutes * 60 +
          kLocalRefreshTimerSeconds;
}

} // anonymous namespace

@implementation Activation

+ (id) sharedActivation
{
   static Activation* sharedActivation = nil;
   @synchronized(self)
   {
      if (sharedActivation == nil)
      {
         sharedActivation = [[self alloc] init];
      }
   }
   return sharedActivation;
}

- (BOOL) allowProductUsage
{
   return rstudio::core::activation::allowProductUsage(kGracePeriodDays);
}

- (std::string) currentLicenseStateMessage
{
   return core::activation::currentLicenseStateMessage(kGracePeriodDays, kWarningWindowDays);
}

- (std::string) licenseStatus
{
   return core::activation::licenseStatus(licenseManager_);
}

- (BOOL) getInitialLicenseWithPath : (rstudio::core::FilePath&) installPath
                           devMode : (BOOL) devMode
{
   if (![self findLicenseManagerPathInInstall: installPath devMode: devMode])
   {
      core::activation::setLicenseExpired();
      showErrorMsg("Required product component not found.");
      return FALSE;
   }

   // if no previous license-mode setting, try to populate from environment
   licenseManager_.mode = desktop::optionsPro().getLicenseMode();
   if (licenseManager_.mode == core::activation::LICENSE_UNKNOWN)
   {
      [self setLicenseModeFromEnvironment];
   }

   [self updateProxySetting];

   if (licenseManager_.mode == core::activation::LICENSE_UNKNOWN ||
       (licenseManager_.mode == core::activation::LICENSE_REMOTE &&
        licenseManager_.licenseServer.empty()))
   {
      // TODO (gary) attempt licensing server autodiscover
      // probably want some modal progress UI with cancel option
      // if successful save in licenseManager_.licenseServer and set licenseManager_.mode
      // to LICENSE_REMOTE
   }

   // invoke "license-manager initialize --userspace"
   if (!rstudio::core::activation::initialize(licenseManager_, true /*userspace*/))
   {
      core::activation::setLicenseExpired();
      showErrorMsg("Unable to initialize license.");
      return FALSE;
   }

   // Local license mode, which will try to start a trial if not currently
   // activated with a license key.
   if (licenseManager_.mode == core::activation::LICENSE_UNKNOWN ||
       licenseManager_.mode == core::activation::LICENSE_LOCAL)
   {
      licenseManager_.mode = core::activation::LICENSE_LOCAL;
      desktop::optionsPro().setLicenseMode(licenseManager_.mode);

      [self updateLicenseState];

      // schedule periodic additional updates
      [self performSelector: @selector(onUpdateLicenseState)
                 withObject: nil
                 afterDelay: localRefreshIntervalSeconds()];
  }
   else if (licenseManager_.mode == core::activation::LICENSE_REMOTE)
   {
      // acquire our initial lease on the floating license
      [self acquireLicense];
   }
   else
   {
      core::activation::setLicenseExpired();
      showErrorMsg("Unsupported license type.");
      return FALSE;
   }

   if (![self allowProductUsage])
   {
      // TODO (gary) show licensing dialog so user can enter product key,
      // or licensing server, etc. After that, must restart.
      std::string message = [self currentLicenseStateMessage];
      if (message.empty())
         message = "No RStudio Pro License available.";
      showErrorMsg(message);
      return FALSE;
   }
   return TRUE;
}

- (void) acquireLicense
{
   // TODO (gary) invoke core::activation::acquireLicense
}

- (BOOL) updateLicenseState
{
   return core::activation::updateLicenseState(licenseManager_);
}

- (void) onUpdateLicenseState
{
   [self updateLicenseState];
   if (![self allowProductUsage])
   {
      std::string js = "window.desktopHooks.licenseLost(\"" + [self currentLicenseStateMessage] + "\")";
      [[MainFrameController instance] evaluateJavaScript: [NSString stringWithUTF8String: js.c_str()]];
   }
   else
   {
      [self performSelector: @selector(onUpdateLicenseState)
                 withObject: nil
                 afterDelay: localRefreshIntervalSeconds()];
   }
}

- (BOOL) findLicenseManagerPathInInstall : (const core::FilePath&) installPath
                                 devMode : (BOOL) devMode
{
   FilePath activationPath;
   if (devMode)
   {
      FilePath currentPath = FilePath::safeCurrentPath(installPath);
      activationPath = currentPath.complete("activation/Debug/license-manager");
   }
   
   if (activationPath.empty())
   {
      // check for running in a bundle
      if (installPath.complete("Info.plist").exists())
      {
         activationPath = installPath.complete("MacOS/license-manager");
      }
      else
      {
         activationPath = installPath.complete("bin/license-manager");
      }
   }
   core::system::fixupExecutablePath(&activationPath);
   licenseManager_.licenseManagerPath = activationPath;
   
   // if the license manager doesn't exist then we are unlicensed
   if (!licenseManager_.licenseManagerPath.exists())
   {
      return FALSE;
   }
   return TRUE;
}

- (void) setLicenseModeFromEnvironment
{
   licenseManager_.mode = desktop::optionsPro().getLicenseMode();
   if (licenseManager_.mode == core::activation::LICENSE_UNKNOWN)
   {
      // If license mode hasn't been set, set from optional environment variables. These could
      // be pushed by a system-management tool.
      std::string initialMode = core::system::getenv("RSTUDIO_PRO_LICENSE_MODE");
      if (initialMode == kLicenseTypeLocal)
      {
         licenseManager_.mode = core::activation::LICENSE_LOCAL;
      }
      else if (initialMode == kLicenseTypeRemote)
      {
         licenseManager_.licenseServer = core::activation::LICENSE_REMOTE;
         licenseManager_.licenseServer = core::system::getenv("RSTUDIO_PRO_LICENSE_SERVER");
      }
      else
      {
         LOG_ERROR_MESSAGE("Ignoring unknown RSTUDIO_PRO_LICENSE_MODE environment value");
      }
      
      if (licenseManager_.mode != core::activation::LICENSE_UNKNOWN)
      {
         desktop::optionsPro().setLicenseMode(licenseManager_.mode);
      }
   }
}

- (void) updateProxySetting
{
   // TODO (gary) look for proxy settings via environment variables?
   // $http_proxy, $all_proxy, etc? do it everytime?
   licenseManager_.proxy.clear();
}

- (void) showLicenseDialog
{
   LicenseDialog::showLicenseDialog();
}

@end
