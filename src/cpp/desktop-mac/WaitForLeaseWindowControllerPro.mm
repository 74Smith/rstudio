/*
 * WaitForLeaseWindowControllerPro.mm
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

#import "WaitForLeaseWindowControllerPro.h"

#import <AppKit/NSApplication.h>

#include <core/Error.hpp>
#include <core/Log.hpp>

@implementation WaitForLeaseWindowController

- (id) initWithDelegate: (id<AcquiringLease>) delegate;
{
   delegate_ = delegate;
   return [super initWithWindowNibName:@"WaitForLeasePro" owner: self];
}

- (void) windowDidLoad
{
   [NSApp activateIgnoringOtherApps: YES];
   [[self window] makeKeyAndOrderFront:self];
   [[self window] center];
   
   [self performSelector: @selector(onCheckLicenseResponseState)
              withObject: nil
              afterDelay: 1.0 /*seconds*/];
}

- (void) onCheckLicenseResponseState
{
   if ([delegate_ leaseResponse])
   {
      gotResponse_ = TRUE;
      [self close];
      if (delegate_)
         [delegate_ acquisitionCompleted];
      return;
   }
   
   [self performSelector: @selector(onCheckLicenseResponseState)
              withObject: nil
              afterDelay: 0.1 /*seconds*/];
}

- (void) windowWillClose: (NSNotification *) notification
{
   if (!gotResponse_ && delegate_)
   {
      [delegate_ acquisitionCancelled];
   }
}

@end
