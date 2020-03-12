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
#include <core/system/Crypto.hpp>
#include <core/activation/ActivationMessage.hpp>

#include <shared_core/SafeConvert.hpp>
#include <shared_core/json/Json.hpp>

#include <boost/random/mersenne_twister.hpp>
#include <boost/random/uniform_int.hpp>
#include <boost/random/variate_generator.hpp>
#include <boost/format.hpp>

#include "limelm-config.h"

using namespace rstudio::core;

// pre-shared AES key for sensitive trial data
unsigned char trialKey[]   = {  4, 238,  75,  67, 240, 116, 242,   6, 
                               26,  82,  51,  38, 159, 222, 217,   9 };
unsigned char trialToken[] = { 82,   4,   8, 114, 157,  79,  83,  66,
                               81,  88, 184, 225,   8, 115, 118,  96 };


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

// Save the date that the trial expires. Storing the raw date in the config would make it trivial to
// extend trials indefinitely by hand-editing the configuration file to move the date, so we use
// some crypto here to make it difficult. This is not meant to be bulletproof but will discourage
// casual manipulation.
// 
// The expiry date is stored as follows:
//
// 16 bytes - Random AES IV (initialization vector)
// 32 bytes - AES payload: 
//            8 bytes  - Random padding
//            8 bytes  - Expiration time (ms since epoch/time_t)
//            16 bytes - Token (static)
// 
void VerifyConfig::setTrialExpiryDate(time_t expires)
{
   // create 16 random bytes for the aes initialization vector
   static boost::mt19937 gen(std::time(nullptr));
   boost::uniform_int<> dist(0, 256);  
   boost::variate_generator<boost::mt19937&, boost::uniform_int<> > var(gen, dist);
   std::vector<unsigned char> iv;
   for (unsigned i = 0; i < 16; i++)
      iv.push_back(var());

   std::cerr << "created iv: " << static_cast<int>(iv[0]) << std::endl;

   // create another set of random bytes; these will pad the time_t to the size of an AES block (128
   // bits/16 bytes)
   std::vector<unsigned char> data;
   for (unsigned j = 0; j < (16 - sizeof(time_t)); j++)
      data.push_back(var());

   // add the raw data from the expiration time
   unsigned char *pExpiry = static_cast<unsigned char*>(static_cast<void*>(&expires));
   for (unsigned k = 0; k < sizeof(time_t); k++)
      data.push_back(*(pExpiry + k));

   // add token at the end; we'll make sure the same token comes out at the end
   for (unsigned l = 0; l < 16; l++)
      iv.push_back(trialToken[l]);

   // encrypt the expiration time
   std::vector<unsigned char> key(trialKey, trialKey + 16);
   std::vector<unsigned char> encrypted;
   std::string encoded;
   core::system::crypto::aesEncrypt(data, key, iv, &encrypted);

   // combine the iv and the encrypted time to get the final value to store
   std::vector<unsigned char> value;
   std::copy(iv.begin(), iv.end(), std::back_inserter(value));
   std::copy(encrypted.begin(), encrypted.end(), std::back_inserter(value));

   core::system::crypto::base64Encode(&value[0], gsl::narrow_cast<int>(value.size()),
         &encoded);

   // save it to the settings file as the trial token
   settings_.beginUpdate();
   settings_.set("TrialToken", encoded);
   settings_.endUpdate();
}

int VerifyConfig::trialDaysRemaining() const
{
   // read trial token from settings; no days remaining if it's missing
   std::string token = settings_.get("TrialToken", "");
   if (token.empty())
   {
      std::cerr << "no trial token found" << std::endl;
      return 0;
   }
   std::cerr << "decrypting token " << token << std::endl;

   // extract the raw encrypted data
   std::vector<unsigned char> encrypted;
   Error error = core::system::crypto::base64Decode(token, &encrypted);
   if (error)
   {
      std::cerr << "base64 error: " << error.getMessage() << std::endl;
      return 0;
   }

   // we expect at least 48 bytes of data
   if (encrypted.size() < 48)
   {
      std::cerr << "not enough bytes: " << encrypted.size() << std::endl;
      return 0;
   }
   std::cerr << "got enough bytes: " << encrypted.size() << std::endl;

   // extract and remove the initialization vector from the first set of bytes
   std::vector<unsigned char> iv;
   std::copy(encrypted.begin(), encrypted.begin() + 16, std::back_inserter(iv));
   std::cerr << "read iv: " << static_cast<int>(iv[0]) << std::endl;
   encrypted.erase(encrypted.begin(), encrypted.begin() + 16);

   // decrypt the remainder
   std::vector<unsigned char> decrypted;
   std::vector<unsigned char> key(trialKey, trialKey + 16);
   error = core::system::crypto::aesDecrypt(encrypted, key, iv, &decrypted);
   if (error)
   {
      std::cerr << "decrypt failed: " << error.getMessage() << std::endl;
      return 0;
   }

   // read actual expiration time
   time_t expires;
   int start = 16 - sizeof(time_t);
   for (int i = start; i < 16; i++)
   {
      static_cast<unsigned char*>(static_cast<void*>(&expires))[i - start] = decrypted[i];
   }
   std::cerr << "read expiration time " << expires << std::endl;

   // validate token
   for (int j = 16; j < 32; j++)
   {
      if (decrypted[j] != trialToken[j - 16])
      {
         std::cerr << "mismatched token at " << j << ": " << decrypted[j] << " - " << trialToken[j - 16] << std::endl;
         return 0;
      }
   }

   time_t now = std::time(nullptr);

   if (now > expires)
   {
      std::cerr << "trial already expired: " << now;
      return 0;
   }

   // compute difference in milliseconds
   time_t diff = expires - now;

   // return the difference in days
   return static_cast<int>(diff / (1000 * 60 * 60 * 24));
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
