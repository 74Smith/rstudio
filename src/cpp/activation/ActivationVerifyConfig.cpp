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

#include <core/activation/LicenseError.hpp>
#include <core/system/System.hpp>
#include <core/json/Json.hpp>
#include <tuple>

#include "limelm-config.h"

using namespace rstudio::core;

namespace rstudio {
namespace activation {

namespace {

// for indexing tuple returnd by following function
enum VCInfo { kPath, kIsUserspace };

std::tuple<std::string/*path*/, bool/*userspace*/> getExistingVerifyConfigPath()
{
   FilePath adminConfig = FilePath(LICENSE_MANAGER_VERIFY_CONFIG);
   if (adminConfig.exists())
   {
      return std::make_tuple(adminConfig.absolutePathNative(), false);
   }

   FilePath userConfig = core::system::userSettingsPath(
                                         core::system::userHomePath("R_USER|HOME"),
                                         LICENSE_MANAGER_USER_VERIFY_CONFIG).complete("verify");
   if (userConfig.exists())
   {
      return std::make_tuple(userConfig.absolutePathNative(), true );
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
   Error error = settings_.initialize(getVerifyConfigPath(userspaceInit));
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }

   if (initialize)
   {
      // initialize command; write determined userspace mode
      settings_.set("userspace", userspace_);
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

FilePath VerifyConfig::getVerifyConfigPath(bool userspaceInit)
{
   // existing admin-space config file always wins
   FilePath adminConfig = FilePath(LICENSE_MANAGER_VERIFY_CONFIG);
   if (adminConfig.exists())
   {
      return adminConfig;
   }

   FilePath userConfig = core::system::userSettingsPath(
                                         core::system::userHomePath("R_USER|HOME"),
                                         LICENSE_MANAGER_USER_VERIFY_CONFIG).complete("verify");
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
   json["userspace"] = std::get<VCInfo::kIsUserspace>(pathInfo);
   json["initialized"] = !path.empty();
   json["result"] = static_cast<int>(core::activation::LicError::OK);

   std::ostringstream ostr;
   core::json::write(json, ostr);
   std::cout << ostr.str() << "\n";
   std::cout.flush();
}

} // namespace activation
} // namespace rstudio
