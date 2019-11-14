/*
 * ActivationVerifyConfig.cpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#include "ActivationVerifyConfig.hpp"

#include <iostream>

#include "ActivationSystem.hpp"

#include <core/system/System.hpp>
#include <shared_core/json/Json.hpp>

#include "limelm-config.h"

using namespace rstudio::core;

namespace rstudio {
namespace activation {

namespace {

// for indexing tuple returned by following function
enum VCInfo { kPath, kIsUserspace };

std::tuple<std::string/*path*/, bool/*userspace*/> getExistingVerifyConfigPath()
{
   FilePath adminConfig = adminVerifyConfigPath(false);
   if (adminConfig.exists())
   {
      return std::make_tuple(adminConfig.getAbsolutePathNative(), false);
   }

   FilePath userConfig = core::system::userSettingsPath(
                                         core::system::userHomePath("R_USER|HOME"),
                                         LICENSE_MANAGER_USER_VERIFY_CONFIG).completePath("verify");
   if (userConfig.exists())
   {
      return std::make_tuple(userConfig.getAbsolutePathNative(), true );
   }

   return std::make_tuple(std::string(), false);
}

} // anonymous namespace

VerifyConfig& verifyConfig()
{
   static VerifyConfig instance;
   return instance;
}

core::Error VerifyConfig::init(bool initialize, bool userspaceInit)
{
   if (userspaceInit && !initialize)
   {
      userspaceInit = false;
   }

   // Side effect of following call: sets userspace_ to reflect actual determination on whether
   // licensing is running in userspace mode or regular mode.
   FilePath verifyConfigPath = getVerifyConfigPath(userspaceInit);
   if (verifyConfigPath.isEmpty())
   {
      return systemError(boost::system::errc::no_such_file_or_directory, ERROR_LOCATION);
   }
   Error error = settings_.initialize(verifyConfigPath);
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   if (initialize)
   {
      // don't try to write settings if we don't have sufficient priv
      if (userspace_ || core::system::effectiveUserIsRoot())
      {
         // Create parent folder (if needed) for non-userspace config. This is especially
         // important on Windows desktop, where the creator of that folder ends up with
         // read/write permission for folder's contents; we prefer regular users have
         // only read permission, to match the Posix model. So want this to be done now
         // when we know it's running as administrator.
         if (!userspace_)
            adminVerifyConfigPath(true);

         // initialize command; write determined userspace mode
         settings_.beginUpdate();
         settings_.set("userspace", userspace_);
         settings_.endUpdate();
      }
   }

   return Success();
}

void VerifyConfig::update(const std::string& proxy, bool offline)
{
   settings_.beginUpdate();
   settings_.set("proxy", proxy);
   settings_.set("offline", offline);
   settings_.endUpdate();
}

void VerifyConfig::setLicenseMode(const std::string& mode)
{
   settings_.beginUpdate();
   settings_.set(kLicenseModeSetting, mode);
   settings_.endUpdate();
}

void VerifyConfig::setTrialStarted()
{
   settings_.beginUpdate();
   settings_.set("TrialStarted", true);
   settings_.endUpdate();
}

std::string VerifyConfig::proxy() const
{
   return settings_.get("proxy", "");
}

bool VerifyConfig::offline() const
{
   return settings_.getBool("offline", false);
}

bool VerifyConfig::userspace() const
{
   return userspace_;
}

std::string VerifyConfig::licenseMode() const
{
   return settings_.get(kLicenseModeSetting, kLicenseModeUnknown);
}

bool VerifyConfig::trialStarted() const
{
   return settings_.getBool("TrialStarted", false);
}

FilePath VerifyConfig::getVerifyConfigPath(bool userspaceInit)
{
   // existing admin-space config file always wins
   FilePath adminConfig = adminVerifyConfigPath(false);
   if (adminConfig.exists())
   {
      return adminConfig;
   }

   FilePath userConfig = core::system::userSettingsPath(
                                         core::system::userHomePath("R_USER|HOME"),
                                         LICENSE_MANAGER_USER_VERIFY_CONFIG).completePath("verify");
   if (userConfig.exists() || userspaceInit)
   {
      // either already have a user-mode file, or requested it be created
      userspace_ = true;
      return userConfig;
   }

   // default to admin mode
   return adminConfig;
}

/*static*/
void VerifyConfig::reportVerifyPath()
{
   auto pathInfo = getExistingVerifyConfigPath();
   json::Object json;

   std::string path = std::get<VCInfo::kPath>(pathInfo);
   json["path"] = path;
   json["license-scope"] = std::get<VCInfo::kIsUserspace>(pathInfo) ? "user" : "system";
   json["initialized"] = !path.empty();
   json["result"] = static_cast<int>(core::activation::LicError::OK);

   json.write(std::cout);
   std::cout << "\n";
   std::cout.flush();
}

} // namespace activation
} // namespace rstudio
