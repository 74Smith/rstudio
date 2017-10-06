/*
 * Activation.mm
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

#import "Activation.h"

#include <core/activation/Activation.hpp>

#include <boost/format.hpp>
#include <boost/bind.hpp>

#include <core/Error.hpp>
#include <core/DateTime.hpp>

#include <core/system/ShellUtils.hpp>

using namespace rstudio;

namespace {

const int kWarningWindowDays = 15;
const int kGracePeriodDays = 30;

} // anonymous namespace

@implementation Activation

- (id) initWithLicenseManagerPath:(rstudio::core::FilePath&)path
{
   if (self = [super init])
   {
      initialLicense_ = FALSE;
      licenseManagerPath_ = path;
   }
   return self;
}

- (core::Error) getInitialLicense
{
   if (initialLicense_)
   {
      std::string message = "Unexpected error during initialization.";
      LOG_ERROR_MESSAGE(message);
      core::activation::setLicenseExpired();
      return systemError(boost::system::errc::state_not_recoverable,
                         message, ERROR_LOCATION);
   }
   initialLicense_ = true;
   
   // if the license manager doesn't exist then we are unlicensed
   if (!licenseManagerPath_.exists())
   {
      std::string message = "Required product component not found.";
      core::activation::setLicenseExpired();
      LOG_ERROR_MESSAGE(message);
      return systemError(boost::system::errc::state_not_recoverable,
                         message, ERROR_LOCATION);
   }
   
   // TODO (gary) add floating licensing support
   [self updateLicenseState];
   
   // TODO (gary) schedule period updates of local license state
   
   return core::Success();
}

- (BOOL) allowProductUsage
{
   return rstudio::core::activation::allowProductUsage(kGracePeriodDays);
}

- (std::string) activationStateMessage
{
   return core::activation::currentLicenseStateMessage(kGracePeriodDays, kWarningWindowDays);
}

- (BOOL) updateLicenseState
{
   return core::activation::updateLicenseState(licenseManagerPath_, true /*userSpace*/);
}

@end
