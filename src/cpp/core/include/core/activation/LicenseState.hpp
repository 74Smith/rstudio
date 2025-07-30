/*
 * LicenseState.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#ifndef CORE_LICENSE_STATE_HPP
#define CORE_LICENSE_STATE_HPP

#include <core/activation/LicenseError.hpp>

#include <ctime>
#include <boost/date_time/posix_time/posix_time.hpp>

namespace rstudio {
namespace core {
namespace activation {

enum LicenseStatus
{
   LicenseActivated,
   LicenseEvaluation,
   LicenseExpired
};

/**
 * @warning Don't change the order of these enums without careful consideration,
 * because we use basic greater than/less than comparison when gating a feature
 */
enum LicenseTier
{
   RSPLegacy, // 0
   Basic, // 1
   Enhanced, // 2
   Advanced // 3
};

struct LicenseState
{
   // default state is unactivated
   LicenseState()
      : status(LicenseExpired),
        daysLeft(0),
        lastResponseCode(LicError::OK),
        leaseResponse(false),
        users(0),
        sessions(0),
        launcherEnabled(false),
        tier(Advanced),
        skuYear(2023),
        legacyLicense(false),
        productKey("")
   {
   }

   // some creation helpers

   static LicenseState evaluation(int daysLeft,
                                  const std::string& licensee,
                                  uint32_t concurrentUsers,
                                  uint32_t concurrentSessions,
                                  bool launcherEnabled,
                                  LicError code)
   {
      LicenseState state;
      state.status = LicenseEvaluation;
      state.daysLeft = daysLeft;
      state.licensee = licensee;
      state.users = concurrentUsers;
      state.sessions = concurrentSessions;
      state.launcherEnabled = launcherEnabled;
      state.lastResponseCode = code;
      state.tier = Advanced;
      state.skuYear = 2023;
      state.legacyLicense = false;
      return state;
   }

   static LicenseState activated(
         boost::posix_time::ptime expiration,
         const std::string& licensee,
         uint32_t concurrentUsers,
         uint32_t concurrentSessions,
         bool launcherEnabled,
         LicError code,
         LicenseTier tier,
         uint32_t skuYear,
         bool legacyLicense, 
         const std::string& productKey)
   {
      LicenseState state;
      state.status = LicenseActivated;
      state.expiration = expiration;
      state.licensee = licensee;
      state.users = concurrentUsers;
      state.sessions = concurrentSessions;
      state.launcherEnabled = launcherEnabled;
      state.lastResponseCode = code;
      state.tier = tier;
      state.skuYear = skuYear;
      state.legacyLicense = legacyLicense;
      state.productKey = productKey;
      return state;
   }

   static LicenseState expired(const std::string& licensee, LicError code)
   {
      return expired(boost::posix_time::ptime(), licensee, code);
   }

   static LicenseState expired(boost::posix_time::ptime expiration =
                                                boost::posix_time::ptime(),
                               const std::string& licensee = "",
                               LicError code = LicError::OK)
   {
      LicenseState state;
      state.status = LicenseExpired;
      state.expiration = expiration;
      state.licensee = licensee;
      state.lastResponseCode = code;
      return state;
   }

   // activated, evaluation, or expired
   LicenseStatus status;

   // for LicenseEvaluation there will also be daysLeft
   int daysLeft;

   // for LicenseActivated there is always an expiration time
   // for LicenseExpired there might be an expiration time (which we can
   // use to provide a grace period)
   boost::posix_time::ptime expiration;

   // the entity to whom the license belongs, if known
   std::string licensee;

   // result code from last response, if any
   LicError lastResponseCode = LicError::OK;

   // set to true after a lease-request has completed, whether or not successfully
   bool leaseResponse = false;

   // number of allowed concurrent active users - 0 is unlimited
   uint32_t users;

   // number of allowed concurrent active sessions
   uint32_t sessions;

   // whether or not the launcher is enabled
   bool launcherEnabled;

   // the license tier, introduced in 2023.12.0
   LicenseTier tier = LicenseTier::Advanced;

   // the SKU year, introduced in 2023.12.0
   uint32_t skuYear = 2023;

   // is this a pre-2024 license with no tier?
   bool legacyLicense;
   
   // the product key used to activate the license, if applicable
   std::string productKey;
};

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_LICENSE_STATE_HPP
