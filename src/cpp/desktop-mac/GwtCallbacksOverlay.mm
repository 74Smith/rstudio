/*
 * GwtCallbacksOverlay.mm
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

#import "GwtCallbacksOverlay.h"
#import "Utils.hpp"
#import "ActivationOverlay.h"

@implementation GwtCallbacks (GwtCallbacksOverlay)

- (void) showLicenseDialog
{
   // TODO (gary) replace this placeholder with real licensing dialog
   std::string message = [[Activation sharedActivation] licenseStateMessage];
   [NSApp activateIgnoringOtherApps: YES];
   rstudio::desktop::utils::showMessageBox(NSCriticalAlertStyle,
                         @"RStudio Pro",
                         [NSString stringWithUTF8String: message.c_str()]);
}

- (NSString *) getInitMessages
{
   std::string message = [[Activation sharedActivation] activationStateMessage];
   return [NSString stringWithUTF8String:message.c_str()];
}

- (NSString*) getLicenseStatusMessage
{
   // TODO (gary) replace with licenseStatus call once implemented on Mac
   std::string message = [[Activation sharedActivation] licenseStateMessage];
   return [NSString stringWithUTF8String:message.c_str()];
}

- (BOOL) allowProductUsage
{
   return [[Activation sharedActivation] allowProductUsage];
}

@end
