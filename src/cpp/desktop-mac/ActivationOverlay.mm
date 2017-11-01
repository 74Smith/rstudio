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
#include <core/SafeConvert.hpp>

#import "Utils.hpp"
#import "LicenseDialogPro.h"
#import "Options.hpp"
#import "OptionsPro.hpp"
#import "MainFrameController.h"
#import "AcquiringLeasePro.h"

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
   if (desktop::options().runDiagnostics())
      return;

   [NSApp activateIgnoringOtherApps: YES];
   utils::showMessageBox(NSCriticalAlertStyle,
                         @"RStudio Pro",
                         [NSString stringWithUTF8String: message.c_str()]);
}

NSTimeInterval timerValue(NSTimeInterval hours, NSTimeInterval minutes, NSTimeInterval seconds)
{
   return (hours * 60 * 60) + (minutes * 60) + seconds;
}

// how often to revalidate local license key
NSTimeInterval localRefreshIntervalSeconds()
{
   return timerValue(12.0 /*hours*/, 0.0 /*minutes*/, 30.0 /*seconds*/);
}

// how often to test known license status
NSTimeInterval checkLicenseIntervalSeconds()
{
   return timerValue(0.0 /*hours*/, 0.0 /*minutes*/, 10.0 /*seconds*/);
}

boost::posix_time::ptime now()
{
   return boost::posix_time::microsec_clock::universal_time();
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

- (BOOL) getInitialLicenseWithArguments : (NSArray*) arguments
                                   path : (rstudio::core::FilePath&) installPath
                                devMode : (BOOL) devMode;
{
   return [self getInitialLicenseWithArgumentsImpl: arguments
                                              path: installPath
                                           devMode: devMode];
}

- (void) showLicenseDialog
{
   if (!desktop::options().runDiagnostics())
      LicenseDialog::showLicenseDialog();
}

// Private implementation below here to simplify merging with Open Source
/////////////////////////////////////////////////////////////////////////
- (BOOL) getInitialLicenseWithArgumentsImpl : (NSArray*) arguments
                                       path : (rstudio::core::FilePath&) installPath
                                    devMode : (BOOL) devMode;
{
   desktop::optionsPro().initFromCommandLine(arguments);
   
   if (![self findLicenseManagerPathInInstall: installPath devMode: devMode])
   {
      core::activation::setLicenseExpired();
      showErrorMsg("Required product component not found.");
      [NSApp terminate:self];
      return FALSE;
   }

   licenseManager_.proxy = desktop::optionsPro().getLicenseProxy();
   licenseManager_.mode = desktop::optionsPro().getLicenseMode();
   if (licenseManager_.mode == core::activation::LICENSE_UNKNOWN)
   {
      // invoke "license-manager initialize --userspace"
      Error error = rstudio::core::activation::initialize(licenseManager_, true /*userspace*/);
      if (error)
      {
         LOG_ERROR(error);
         core::activation::setLicenseExpired();
         showErrorMsg("Unable to initialize license system.");
         [NSApp terminate:self];
         return FALSE;
      }
   }

   if (desktop::optionsPro().editLicense())
   {
      [self showLicenseDialog];
   }
   
   [self setLicenseManagerFromEnvironment];

   if (licenseManager_.mode == core::activation::LICENSE_UNKNOWN ||
       (licenseManager_.mode == core::activation::LICENSE_REMOTE &&
        licenseManager_.licenseServer.empty()))
   {
      // TODO (gary) attempt licensing server autodiscover
      // probably want some modal progress UI with cancel option
      // if successful save in licenseManager_.licenseServer, set licenseManager_.mode
      // to LICENSE_REMOTE, and update user licensemode preference
   }

   BOOL licenseCheckCompleted = FALSE;
   
   if (licenseManager_.mode == core::activation::LICENSE_UNKNOWN ||
       licenseManager_.mode == core::activation::LICENSE_LOCAL)
   {
      // Default to local license mode if not previously configured or discovery failed
      licenseManager_.mode = core::activation::LICENSE_LOCAL;
      desktop::optionsPro().setLicenseMode(licenseManager_.mode);

      [self updateLicenseState];
      licenseCheckCompleted = TRUE;

      // schedule periodic additional updates
      [self performSelector: @selector(onUpdateLicenseState)
                 withObject: nil
                 afterDelay: localRefreshIntervalSeconds()];
   }
   else if (licenseManager_.mode == core::activation::LICENSE_REMOTE)
   {
      // acquire our initial lease on the floating license; if this is taking more than a
      // couple seconds it will return FALSE, show UI, and callback when done
      licenseCheckCompleted = [self acquireLicense];
      
      // schedule periodic tests of license state (to catch losing the lease)
      [self performSelector: @selector(onCheckLicense)
                 withObject: nil
                 afterDelay: checkLicenseIntervalSeconds()];
   }
   else
   {
      core::activation::setLicenseExpired();
      showErrorMsg("Unsupported license type.");
      [NSApp terminate:self];
      return FALSE;
   }

   if (licenseCheckCompleted)
   {
      if (![self allowProductUsage])
      {
         [self showLicenseDialog];
         [NSApp terminate:self];
         return FALSE;
      }
      else
      {
         return TRUE; // license confirmed
      }
   }
   return FALSE; // don't know license status yet
}

- (BOOL) acquireLicense
{
   int retry = desktop::optionsPro().getLicenseServerRetrySeconds();
   core::activation::acquireLicense(
      licenseManager_,
      safe_convert::numberToString(retry),
      boost::bind(utils::runProgram, _1, _2, _3, _4));
   
   // The user-interface hasn't been shown yet, block briefly to confirm availability of a lease
   // before we let it start.
   const boost::posix_time::milliseconds kResponseTimeout(2000);
   boost::posix_time::ptime startTime = now();
   while (now() - startTime < kResponseTimeout)
   {
      utils::processSupervisor().poll();
      if (core::activation::leaseResponse())
         break;
   }
   
   if (!core::activation::leaseResponse())
   {
      // taking a while, show a dialog that gives user a way to cancel
      pWaitForLeaseWindow_ = [[WaitForLeaseWindowController alloc] initWithDelegate:self];
      [pWaitForLeaseWindow_ showWindow: self];
      return FALSE;
   }
   return TRUE;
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
      [self notifyLostLicense];
   }
   else
   {
      [self performSelector: @selector(onUpdateLicenseState)
                 withObject: nil
                 afterDelay: localRefreshIntervalSeconds()];
   }
}

- (void) onCheckLicense
{
   if (![self allowProductUsage])
   {
      [self notifyLostLicense];
   }
   else
   {
      [self performSelector: @selector(onCheckLicense)
                 withObject: nil
                 afterDelay: checkLicenseIntervalSeconds()];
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

- (void) setLicenseManagerFromEnvironment
{
   // once license mode is known, we no longer pay attention to these
   // environment variables; they are intended as an optional first-time
   // configuration technique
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
         // must also supply URL of license-server
         licenseManager_.licenseServer = core::system::getenv("RSTUDIO_PRO_LICENSE_SERVER");
         if (!licenseManager_.licenseServer.empty())
         {
            Error error = rstudio::core::activation::setLicenseServer(licenseManager_);
            if (error)
            {
               LOG_ERROR(error);
            }
            else
            {
               licenseManager_.mode = core::activation::LICENSE_REMOTE;
            }
         }
      }
      else
      {
         LOG_ERROR_MESSAGE("Ignoring unknown RSTUDIO_PRO_LICENSE_MODE environment value");
      }
      
      if (licenseManager_.mode != core::activation::LICENSE_UNKNOWN)
      {
         desktop::optionsPro().setLicenseMode(licenseManager_.mode);
      }
      
      licenseManager_.proxy = core::system::getenv("RSTUDIO_PRO_LICENSE_PROXY");
      desktop::optionsPro().setLicenseProxy(licenseManager_.proxy);
   }
}

- (void) notifyLostLicense
{
   std::string js = "window.desktopHooks.licenseLost(\"" + [self currentLicenseStateMessage] + "\")";
   [[MainFrameController instance] evaluateJavaScript: [NSString stringWithUTF8String: js.c_str()]];
}

- (void) acquisitionCancelled
{
   [self showLicenseDialog];
   [NSApp terminate:self];
}

- (void) acquisitionCompleted
{
   if (![self allowProductUsage])
   {
      [self showLicenseDialog];
      [NSApp terminate:self];
   }
   else
   {
      if (![NSApp delegate])
      {
         LOG_ERROR_MESSAGE("Unable to notify app that we have a license");
         [NSApp terminate:self];
         return;
      }
      [((AppDelegate*)[NSApp delegate]) launchFirstSession];
   }
}

- (BOOL) leaseResponse
{
   return core::activation::leaseResponse();
}

@end
