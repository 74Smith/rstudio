/*
 * OptionsPro.hpp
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

#ifndef DESKTOP_OPTIONS_PRO_HPP
#define DESKTOP_OPTIONS_PRO_HPP

#include <string>
#include <vector>

#include <boost/utility.hpp>

#include <core/FilePath.hpp>
#include <core/activation/LicenseManager.hpp>

#import <Foundation/NSArray.h>

namespace rstudio {
namespace desktop {

class OptionsPro;
OptionsPro& optionsPro();
   
class OptionsPro : boost::noncopyable
{
public:
   void initFromCommandLine(NSArray* arguments);
   void setLicenseMode(core::activation::LicenseMode mode);
   core::activation::LicenseMode getLicenseMode() const;
   
   void setLicenseServerRetrySeconds(int seconds);
   int getLicenseServerRetrySeconds() const;

   void setLicenseProxy(const std::string& proxy);
   std::string getLicenseProxy() const;

   bool editLicense() const;
   
private:
   OptionsPro() : editLicense_(false)
   {
   }
   friend OptionsPro& optionsPro();
   
   bool editLicense_;
};
   
} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_OPTIONS_PRO_HPP
