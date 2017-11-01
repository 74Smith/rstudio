/*
 * OptionsPro.mm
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

#import "OptionsPro.hpp"

#import <Foundation/NSUserDefaults.h>
#import <Foundation/NSString.h>

using namespace rstudio;
using namespace rstudio::core;

namespace rstudio {
namespace desktop {

#define kLicenseMode @"licenseMode"
#define kServerLicenseRetry @"licenseRetry"
#define kProxy @"licenseProxy"
#define kEditLicense @"--edit-license"

using namespace core;

OptionsPro& optionsPro()
{
   static OptionsPro singleton;
   return singleton;
}

void OptionsPro::initFromCommandLine(NSArray* arguments)
{
   for (NSString* arg in arguments)
   {
      if ([arg isEqualToString: kEditLicense])
         editLicense_ = true;
   }
}

void OptionsPro::setLicenseMode(activation::LicenseMode mode)
{
   [[NSUserDefaults standardUserDefaults] setInteger: mode forKey: kLicenseMode];
}

activation::LicenseMode OptionsPro::getLicenseMode() const
{
   NSInteger mode = [[NSUserDefaults standardUserDefaults] integerForKey:kLicenseMode];
   
   if (mode < 0 || mode >= static_cast<NSInteger>(activation::LICENSE_MAX))
      mode = static_cast<NSInteger>(activation::LICENSE_UNKNOWN);
   return static_cast<activation::LicenseMode>(mode);
}

void OptionsPro::setLicenseServerRetrySeconds(int seconds)
{
   [[NSUserDefaults standardUserDefaults] setInteger: seconds forKey: kServerLicenseRetry];
}

int OptionsPro::getLicenseServerRetrySeconds() const
{
   // seconds to wait between floating license server retries; zero for no retries
   return [[NSUserDefaults standardUserDefaults] integerForKey:kServerLicenseRetry];
}

void OptionsPro::setLicenseProxy(const std::string& proxy)
{
   [[NSUserDefaults standardUserDefaults] setObject: [NSString stringWithUTF8String: proxy.c_str()]
                                             forKey: kProxy];
}

std::string OptionsPro::getLicenseProxy() const
{
   NSString *pProxy = [[NSUserDefaults standardUserDefaults] stringForKey: kProxy];
   if (!pProxy)
      return std::string();
   
   return [pProxy UTF8String];
}

bool OptionsPro::editLicense() const
{
   return editLicense_;
}

} // namespace desktop
} // namespace rstudio

