/*
 * LicenseState.hpp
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

#ifndef CORE_LICENSE_STATE_HPP
#define CORE_LICENSE_STATE_HPP

#include <ctime>
#include <string>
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

struct LicenseState
{
   // default state is unactivated
   LicenseState()
      : status(LicenseExpired), daysLeft(0), leaseResponse(false)
   {
   }

   // some creation helpers

   static LicenseState evaluation(int daysLeft, 
         const std::string& licensee = "")
   {
      LicenseState state;
      state.status = LicenseEvaluation;
      state.daysLeft = daysLeft;
      state.licensee = licensee;
      return state;
   }

   static LicenseState activated(boost::posix_time::ptime expiration,
         const std::string& licensee = "")
   {
      LicenseState state;
      state.status = LicenseActivated;
      state.expiration = expiration;
      state.licensee = licensee;
      return state;
   }

   static LicenseState expired(const std::string& licensee)
   {
      return expired(boost::posix_time::ptime(), licensee);
   }

   static LicenseState expired(boost::posix_time::ptime expiration =
                                                boost::posix_time::ptime(),
                               const std::string& licensee = "")
   {
      LicenseState state;
      state.status = LicenseExpired;
      state.expiration = expiration;
      state.licensee = licensee;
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
   
   // set to true after a lease-request has completed, whether or not successfully
   bool leaseResponse;

   // the entity to whom the license belongs, if known
   std::string licensee;
};

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_LICENSE_STATE_HPP
