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

#define LICENSE_OK                        ((HRESULT)0x00000000L)
#define LICENSE_FAIL                      ((HRESULT)0x00000001L)

#define LICENSE_ACCOUNT_CANCELED          ((HRESULT)0x00000002L)
#define LICENSE_ACTIVATE                  ((HRESULT)0x00000003L)
#define LICENSE_ACTIVATED                 ((HRESULT)0x00000004L)
#define LICENSE_ALREADY_ACTIVATED         ((HRESULT)0x00000005L)
#define LICENSE_ALREADY_VERIFIED_TRIAL    ((HRESULT)0x00000006L)
#define LICENSE_ANDROID_NOT_INIT          ((HRESULT)0x00000007L)
#define LICENSE_COM                       ((HRESULT)0x00000008L)
#define LICENSE_DATES                     ((HRESULT)0x00000009L)
#define LICENSE_DECODE                    ((HRESULT)0x0000000AL)
#define LICENSE_DECRYPT                   ((HRESULT)0x0000000BL)
#define LICENSE_EDATA_LONG                ((HRESULT)0x0000000CL)
#define LICENSE_EXPIRED                   ((HRESULT)0x0000000DL)
#define LICENSE_FEATURES_CHANGED          ((HRESULT)0x0000000EL)
#define LICENSE_FIELDS                    ((HRESULT)0x0000000FL)
#define LICENSE_FLAGS                     ((HRESULT)0x00000010L)
#define LICENSE_HMAC                      ((HRESULT)0x00000011L)
#define LICENSE_IN_SANDBOX                ((HRESULT)0x00000012L)
#define LICENSE_INET                      ((HRESULT)0x00000013L)
#define LICENSE_INET_DELAYED              ((HRESULT)0x00000014L)
#define LICENSE_INET_TIMEOUT              ((HRESULT)0x00000015L)
#define LICENSE_INSUFFICIENT_BUFFER       ((HRESULT)0x00000016L)
#define LICENSE_INUSE                     ((HRESULT)0x00000017L)
#define LICENSE_INVALID_ARGS              ((HRESULT)0x00000018L)
#define LICENSE_INVALID_FLAGS             ((HRESULT)0x00000019L)
#define LICENSE_INVALID_HANDLE            ((HRESULT)0x0000001AL)
#define LICENSE_KEY_FOR_TURBOFLOAT        ((HRESULT)0x0000001BL)
#define LICENSE_LEASE_EXISTS              ((HRESULT)0x0000001CL)
#define LICENSE_LENGTH                    ((HRESULT)0x0000001DL)
#define LICENSE_LICENSE_TYPE              ((HRESULT)0x0000001EL)
#define LICENSE_MUST_SPECIFY_TRIAL_TYPE   ((HRESULT)0x0000001FL)
#define LICENSE_MUST_USE_TRIAL            ((HRESULT)0x00000020L)
#define LICENSE_NETWORK_ADAPTERS          ((HRESULT)0x00000021L)
#define LICENSE_NO_CALLBACK               ((HRESULT)0x00000022L)
#define LICENSE_NO_FREE_LEASES            ((HRESULT)0x00000023L)
#define LICENSE_NO_LEASE                  ((HRESULT)0x00000024L)
#define LICENSE_NO_MORE_DEACTIVATIONS     ((HRESULT)0x00000025L)
#define LICENSE_NO_MORE_TRIALS_ALLOWED    ((HRESULT)0x00000026L)
#define LICENSE_NO_SERVER                 ((HRESULT)0x00000027L)
#define LICENSE_NOT_LICENSE               ((HRESULT)0x00000028L)
#define LICENSE_OPEN                      ((HRESULT)0x00000029L)
#define LICENSE_PARSE                     ((HRESULT)0x0000002AL)
#define LICENSE_PDETS                     ((HRESULT)0x0000002BL)
#define LICENSE_PERMISSION                ((HRESULT)0x0000002CL)
#define LICENSE_PKEY                      ((HRESULT)0x0000002DL)
#define LICENSE_PRODUCT                   ((HRESULT)0x0000002EL)
#define LICENSE_REVOKED                   ((HRESULT)0x0000002FL)
#define LICENSE_SIGNATURE                 ((HRESULT)0x00000030L)
#define LICENSE_TRIAL                     ((HRESULT)0x00000031L)
#define LICENSE_TRIAL_EUSED               ((HRESULT)0x00000032L)
#define LICENSE_TRIAL_EXPIRED             ((HRESULT)0x00000033L)
#define LICENSE_UPGRADE_LIBRARY           ((HRESULT)0x00000034L)
#define LICENSE_USERNAME_NOT_ALLOWED      ((HRESULT)0x00000035L)
#define LICENSE_VM                        ((HRESULT)0x00000036L)
#define LICENSE_WRONG_SERVER_PRODUCT      ((HRESULT)0x00000037L)
#define LICENSE_WRONG_TIME                ((HRESULT)0x00000038L)

struct LicenseError
{
   LicenseError(HRESULT hr, const std::string& message) : hr(hr), message(message) {}

   HRESULT hr; // One of the above HRESULT values
   std::string message; // Message produced by the activation context
};

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_LICENSE_ERROR_HPP
