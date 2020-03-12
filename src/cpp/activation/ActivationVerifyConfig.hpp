/*
 * ActivationVerifyConfig.hpp
 *
 * Copyright (C) 2009-18 by RStudio, PBC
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

#ifndef ACTIVATION_VERIFY_CONFIG_HPP
#define ACTIVATION_VERIFY_CONFIG_HPP

#include <boost/noncopyable.hpp>

#include <core/Settings.hpp>
#include <shared_core/Error.hpp>

namespace rstudio {
namespace activation {

// singleton
class VerifyConfig ;
VerifyConfig& verifyConfig();

// constants
#define kLicenseModeSetting "licenseMode"
#define kLicenseModeUnknown "unknown"
#define kLicenseModeLocal   "local"
#define kLicenseModeRemote  "remote"

class VerifyConfig : boost::noncopyable
{
public:
   // The verify-config file can be either in a location requiring admin access to modify,
   // or in a location under the user profile. The former is typically used by server products,
   // the latter by desktop products.
   //
   // The default is to require admin access. To set for user-level access, invoke with
   // "initialize --userspace" before any other commands. This will force creation of
   // the file in userspace, and subsequent commands will find it and operate in user-space mode.
   //
   // If there is already a admin-space file, the "userspaceInit" flag will be ignored.
   core::Error init(bool initialize, bool userspaceInit);

   void update(const std::string& proxy, bool offline);

   void setLicenseMode(const std::string& mode);

   void setTrialStarted();

   void setTrialExpiryDate(time_t expires);

   std::string proxy() const;
   bool offline() const;
   bool userspace() const;
   std::string licenseMode() const;
   bool trialStarted() const;
   int trialDaysRemaining() const;

   // Output info about verify-config file to stdout, as JSON. Examples:
   //
   // If license-manager initialize not yet run:
   //
   //    {"initialized":false,"path":"","license-scope":"system"}
   //
   // license-manager initialize:
   //
   //   {"initialized":true,"path":"/var/lib/rstudio-desktop/verify","license-scope":"system"}
   //
   // License-manager initialize --userspace:
   //
   //  {"initialized":true,"path":"/Users/gary/.rstudio-desktop/verify","license-scope":"user"}
   //
   static void reportVerifyPath();

private:
   core::FilePath getVerifyConfigPath(bool userspaceInit);

private:
   bool userspace_ = false;
   core::Settings settings_;
};

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_VERIFY_CONFIG_HPP

