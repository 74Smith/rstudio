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
enum LicenseEdition
{
   RSPLegacy, // 0
   Basic, // 1
   Standard, // 2
   Advanced // 3
};

enum EditionFeature
{
   Auditing,
   Auditing_RConsole,
   Auditing_RSessions,
   Graphite,
   LoadBalancing,
   Monitoring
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
        edition(Advanced)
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
      state.edition = Advanced;
      return state;
   }

   static LicenseState activated(
         boost::posix_time::ptime expiration,
         const std::string& licensee,
         uint32_t concurrentUsers,
         uint32_t concurrentSessions,
         bool launcherEnabled,
         LicError code,
         LicenseEdition edition)
   {
      LicenseState state;
      state.status = LicenseActivated;
      state.expiration = expiration;
      state.licensee = licensee;
      state.users = concurrentUsers;
      state.sessions = concurrentSessions;
      state.launcherEnabled = launcherEnabled;
      state.lastResponseCode = code;
      state.edition = edition;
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

   // number of allowed concurrent active users
   uint32_t users;

   // number of allowed concurrent active sessions
   uint32_t sessions;

   // whether or not the launcher is enabled
   bool launcherEnabled;

   // the license edition, introduced in 2023.12.0
   LicenseEdition edition = LicenseEdition::Advanced;
};

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_LICENSE_STATE_HPP
