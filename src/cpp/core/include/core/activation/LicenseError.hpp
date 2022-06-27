/*
 * LicenseError.hpp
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

#ifndef CORE_LICENSE_ERROR_HPP
#define CORE_LICENSE_ERROR_HPP

#include <string>

#ifndef _WIN32
   typedef int32_t HRESULT;
#endif

namespace rstudio {
namespace core {
namespace activation {

// Licensing HRESULTs; mapped from internal LimeLM results by license-manager
// Note: keep synced with src/node/desktop/src/core/activation/license-error.ts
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
   DECODE                     = 10,
   DECRYPT                    = 11,
   EDATA_LONG                 = 12,
   EXPIRED                    = 13,
   FEATURES_CHANGED           = 14,
   FIELDS                     = 15,
   FLAGS                      = 16,
   HMAC                       = 17,
   IN_SANDBOX                 = 18,
   INET                       = 19,
   INET_DELAYED               = 20,
   INET_TIMEOUT               = 21,
   INSUFFICIENT_BUFFER        = 22,
   INUSE                      = 23,
   INVALID_ARGS               = 24,
   INVALID_FLAGS              = 25,
   INVALID_HANDLE             = 26,
   KEY_FOR_TURBOFLOAT         = 27,
   LEASE_EXISTS               = 28,
   LENGTH                     = 29,
   LICENSE_TYPE               = 30,
   MUST_SPECIFY_TRIAL_TYPE    = 31,
   MUST_USE_TRIAL             = 32,
   NETWORK_ADAPTERS           = 33,
   NO_CALLBACK                = 34,
   NO_FREE_LEASES             = 35,
   NO_LEASE                   = 36,
   NO_MORE_DEACTIVATIONS      = 37,
   NO_MORE_TRIALS_ALLOWED     = 38,
   NO_SERVER                  = 39,
   NOT_LICENSE                = 40,
   OPEN                       = 41,
   PARSE                      = 42,
   PDETS                      = 43,
   PERMISSION                 = 44,
   PKEY                       = 45,
   PRODUCT                    = 46,
   REVOKED                    = 47,
   SIGNATURE                  = 48,
   TRIAL                      = 49,
   TRIAL_EUSED                = 50,
   TRIAL_EXPIRED              = 51,
   UPGRADE_LIBRARY            = 52,
   USERNAME_NOT_ALLOWED       = 53,
   VM                         = 54,
   WRONG_SERVER_PRODUCT       = 55,
   WRONG_TIME                 = 56,
   INET_TLS                   = 57,
   BROKEN_WMI                 = 58,
   BAD_HOST_ADDRESS           = 59,
   CLIENT_IPC                 = 60,
   SERVER_UUID_MISMATCH       = 61,
   LEASE_DROPPED              = 62,
   LEASE_DROPPED_SLEEP        = 63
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
