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

#import "Utils.hpp"
#import <AppKit/NSApplication.h>

using namespace rstudio;
using namespace rstudio::core;
using namespace rstudio::desktop;

namespace {

const int kWarningWindowDays = 15;
const int kGracePeriodDays = 30;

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

- (BOOL) getInitialLicenseWithPath : (rstudio::core::FilePath&) installPath
                           devMode : (BOOL) devMode
{
   // TODO (gary)
   // look for user's licensing settings, if not found, look for default config file
   // and seed the licensing settings; if that's not found, then try auto-discover of
   // licensing server; if all that fails, then show licensing UI so user can choose
   // between manual entry of licensing server location or entering a license key (plus
   // proxy details)
   
   if (initialLicense_)
   {
      // Only call once
      std::string message = "Unexpected error during initialization.";
      LOG_ERROR_MESSAGE(message);
      core::activation::setLicenseExpired();
      [NSApp activateIgnoringOtherApps: YES];
      utils::showMessageBox(NSCriticalAlertStyle,
                            @"RStudio",
                            [NSString stringWithUTF8String: message.c_str()]);
      return FALSE;
   }
   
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
   licenseManagerPath_ = activationPath;
   initialLicense_ = TRUE;
   
   // if the license manager doesn't exist then we are unlicensed
   if (!licenseManagerPath_.exists())
   {
      std::string message = "Required product component not found.";
      core::activation::setLicenseExpired();
      LOG_ERROR_MESSAGE(message);
      [NSApp activateIgnoringOtherApps: YES];
      utils::showMessageBox(NSCriticalAlertStyle,
                            @"RStudio",
                            [NSString stringWithUTF8String: message.c_str()]);
      return FALSE;
   }
   
   if (!rstudio::core::activation::initialize(licenseManagerPath_, true /*userspace*/))
   {
      std::string message = "Unable to initialize license.";
      core::activation::setLicenseExpired();
      LOG_ERROR_MESSAGE(message);
      [NSApp activateIgnoringOtherApps: YES];
      utils::showMessageBox(NSCriticalAlertStyle,
                            @"RStudio",
                            [NSString stringWithUTF8String: message.c_str()]);
      return FALSE;
   }

   // TODO (gary) add floating licensing support
   [self updateLicenseState];
   
   // TODO (gary) schedule period updates of local license state
   
   if (![self allowProductUsage])
   {
      std::string message = [self activationStateMessage];
      if (message.empty())
         message = "No RStudio Pro License found.";
      [NSApp activateIgnoringOtherApps: YES];
      utils::showMessageBox(NSCriticalAlertStyle,
                            @"RStudio",
                            [NSString stringWithUTF8String: message.c_str()]);
      return FALSE;
   }
   
   // TODO (gary) remove this temporary diagnostic, and surface this message in the
   // Gwt UI status bar
   if (![self activationStateMessage].empty())
   {
      [NSApp activateIgnoringOtherApps: YES];
      utils::showMessageBox(NSCriticalAlertStyle,
                            @"RStudio",
                            [NSString stringWithUTF8String: [self activationStateMessage].c_str()]);
   }
   return TRUE;
}

- (BOOL) allowProductUsage
{
   return rstudio::core::activation::allowProductUsage(kGracePeriodDays);
}

- (std::string) activationStateMessage
{
   return core::activation::currentLicenseStateMessage(kGracePeriodDays, kWarningWindowDays);
}

- (std::string) licenseStateMessage
{
   return core::activation::currentLicenseStateMessage(0, 16000);
}

- (BOOL) updateLicenseState
{
   return core::activation::updateLicenseState(licenseManagerPath_);
}

@end
