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

// license-manager maps TurboFloat, TurboActivate, and LicenseFile codes to this unified
// set of result codes
enum LicenseResult
{
   // General errors
   LicenseOK, // general success
   LicenseFail, // general failure
   LicenseINET, // connection to server failed
   LicenseNoPDET, // failed to load product details file
   LicenseCOMSetup, // error in the COM setup (Windows only)
   LicenseBuffer, // insufficient buffer size
   LicensePermission, // insufficient system permission
   LicenseFlags, // invalid flags
   LicenseInvalidHandle, // invalid handle
   LicenseEnableNetwork, // enable network adapters

   // TurboFloat errors
   LicenseNoServer, // no license server specified
   LicenseNoCallback, // no lease callback specified
   LicenseNoFreeLeases, // no more free leases
   LicenseLeaseExists, // lease already acquired
   LicenseWrongTime, // computer's time out of sync
   LicenseNoLease, // no lease
   LicenseWrongProduct, // wrong product for this license server
   LicenseINETTimeout, // server connection timed out
   LicenseUpgradeLibrary, // old TurboFloat library cannot talk to server
   LicenseUsername, // username not on whitelist

   // TurboActivate errors
   LicenseInvalidPKEY, // invalid product key
   LicenseActivate, // product needs to be activated
   LicenseInUse, // all activations in use
   LicenseRevoked, // product key revoked
   LicenseTrialCorrupt, // trial data corrupted
   LicenseTrialUsed, // trial extension already used
   LicenseHasExpired, // activation expired or system time tampered with
   LicenseVM, // running in a VM
   LicenseSandbox, // running in sandbox
   LicenseDataLength, // extra data too long
   LicenseArgs, // invalid args
   LicenseWrongKeyType, // key is for floating license not local license
   LicenseINETDelayed, // waiting 5 hours before rechecking
   LicenseFeaturesChanged, // features changed
   LicenseAndroidNotInit, // Android
   LicenseDeactivationsUsed, // all deactivations used
   LicenseAccountCanceled, // LimeLM account canceled
   LicenseAlreadyActivated, // app already activated with key
   LicenseAlreadyVerified, // already a verified trial
   LicenseTrialExpired, // trial expired
   LicenseMustSpecifyType, // trial type not specified
   LicenseMustUseTrial, // must call usetrial
   LicenseNoMoreTrials // no more trials
};

struct LicenseState
{
   // default state is unactivated
   LicenseState()
      : status(LicenseExpired), daysLeft(0), leaseResponse(false)
   {
   }

   // some creation helpers

   static LicenseState evaluation(int daysLeft)
   {
      LicenseState state;
      state.status = LicenseEvaluation;
      state.daysLeft = daysLeft;
      return state;
   }

   static LicenseState activated(boost::posix_time::ptime expiration)
   {
      LicenseState state;
      state.status = LicenseActivated;
      state.expiration = expiration;
      return state;
   }

   static LicenseState expired(boost::posix_time::ptime expiration =
                                                boost::posix_time::ptime())
   {
      LicenseState state;
      state.status = LicenseExpired;
      state.expiration = expiration;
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
};

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_LICENSE_STATE_HPP
