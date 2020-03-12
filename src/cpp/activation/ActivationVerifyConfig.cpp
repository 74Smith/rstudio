/*
 * ActivationVerifyConfig.cpp
 *
 * Copyright (C) 2009-20 by RStudio, PBC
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
#include <core/activation/ActivationMessage.hpp>

#include <shared_core/SafeConvert.hpp>
#include <shared_core/json/Json.hpp>

#include <boost/random/mersenne_twister.hpp>
#include <boost/random/uniform_int.hpp>
#include <boost/random/variate_generator.hpp>
#include <boost/format.hpp>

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

void VerifyConfig::setTrialExpiryDate(time_t expires)
{
   // create a random hex double byte generator
   static boost::mt19937 gen(std::time(nullptr));
   boost::uniform_int<> dist(0, 65535);  
   boost::variate_generator<boost::mt19937&, boost::uniform_int<> > var(gen, dist);

   // prepend the some random hex bytes to the expiry time; this (a) helps obfuscate what otherwise
   // looks a lot like a Unix timestamp to a trained eye, to discourage casual manipulation, and (b)
   // ensures a unique hashed value regardless of the timestamp
   std::ostringstream ostr;
   ostr << std::setw(4) << std::setfill('0') << std::hex << static_cast<uint32_t>(var())
        << std::setw(4) << std::setfill('0') << std::hex << static_cast<uint32_t>(var())
        << std::hex << expires;
   std::string expiry = ostr.str();

   // create a signature for the expiry (a "token" in the settings file). 
   std::string token;
   core::activation::sig(expiry, &token);

   // write out the expiry date and the signature.
   settings_.beginUpdate();
   settings_.set("TrialExpiry", expiry);
   settings_.set("TrialToken", token);
   settings_.endUpdate();
}

int VerifyConfig::trialDaysRemaining() const
{
   // read trial fields from settings; no days remaining if they've been deleted
   std::string expiry = settings_.get("TrialExpiry", "");
   if (expiry.empty())
      return 0;
   std::string token = settings_.get("TrialToken", "");
   if (token.empty())
      return 0;

   // extract time from expiry date
   time_t expires = 0;
   try
   {
      // skip first 8 padding digits
      expires = std::stoul(expiry.substr(8), nullptr, 16);
   }
   catch(...)
   {
      return 0;
   }

   return 0;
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
