/*
 * LicenseError.hpp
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

#ifndef CORE_LICENSE_ERROR_HPP
#define CORE_LICENSE_ERROR_HPP

#ifndef _WIN32
   typedef int32_t HRESULT;
#endif

namespace rstudio {
namespace core {
namespace activation {

// Licensing HRESULTs; mapped from internal LimeLM results by license-manager

enum class LicError
{
   OK                         = 0,
   FAIL                       = 1,
   ACCOUNT_CANCELED           = 2,
   ACTIVATE                   = 3,
   ACTIVATED                  = 4,
   ALREADY_ACTIVATED          = 5,
   ALREADY_VERIFIED_TRIAL     = 6,
   ANDROID_NOT_INIT           = 7,
   COM                        = 8,
   DATES                      = 9,
   DECODE                     = 9,
   DECRYPT                    = 10,
   EDATA_LONG                 = 11,
   EXPIRED                    = 12,
   FEATURES_CHANGED           = 13,
   FIELDS                     = 14,
   FLAGS                      = 15,
   HMAC                       = 16,
   IN_SANDBOX                 = 17,
   INET                       = 18,
   INET_DELAYED               = 19,
   INET_TIMEOUT               = 20,
   INSUFFICIENT_BUFFER        = 21,
   INUSE                      = 22,
   INVALID_ARGS               = 23,
   INVALID_FLAGS              = 24,
   INVALID_HANDLE             = 25,
   KEY_FOR_TURBOFLOAT         = 26,
   LEASE_EXISTS               = 27,
   LENGTH                     = 28,
   LICENSE_TYPE               = 29,
   MUST_SPECIFY_TRIAL_TYPE    = 30,
   MUST_USE_TRIAL             = 31,
   NETWORK_ADAPTERS           = 32,
   NO_CALLBACK                = 33,
   NO_FREE_LEASES             = 34,
   NO_LEASE                   = 35,
   NO_MORE_DEACTIVATIONS      = 36,
   NO_MORE_TRIALS_ALLOWED     = 37,
   NO_SERVER                  = 38,
   NOT_LICENSE                = 39,
   OPEN                       = 40,
   PARSE                      = 41,
   PDETS                      = 42,
   PERMISSION                 = 43,
   PKEY                       = 44,
   PRODUCT                    = 45,
   REVOKED                    = 46,
   SIGNATURE                  = 47,
   TRIAL                      = 48,
   TRIAL_EUSED                = 49,
   TRIAL_EXPIRED              = 50,
   UPGRADE_LIBRARY            = 51,
   USERNAME_NOT_ALLOWED       = 52,
   VM                         = 53,
   WRONG_SERVER_PRODUCT       = 54,
   WRONG_TIME                 = 55,
};

struct LicenseError
{
   LicenseError(LicError error, const std::string& message) : licError(error), message(message) {}

   LicError licError;
   std::string message; // Message produced by the activation context
};

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_LICENSE_ERROR_HPP
