/*
 * ActivationRemote.hpp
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

#ifndef CORE_ACTIVATION_REMOTE_HPP
#define CORE_ACTIVATION_REMOTE_HPP

#include <core/activation/Activation.hpp>
#include <core/activation/LicenseState.hpp>

#include <core/system/Process.hpp>
#include <core/Thread.hpp>

namespace rstudio {
namespace core {
namespace activation {

// Start license-manager and have it acquire and holding a floating license lease.
// The license-manager will keep running and periodically attempt to acquire or renew the lease.
//
// The status of the lease is stored in pLicenseState and can be checked via the
// 'allowProductUsage()' api.
//
// When a lease is lost and cannot be immediately reacquired (due to inability to reach
// the license-server, or no available leases), the license-manager will retry every
// 'retrySeconds'.
//
// If verbose is true, the license-manager command "acquire-lease-verbose" will be used
// instead of "acquire-lease". The difference is that "verbose" mode will report the result
// of every failed retry attempt, whereas non-verbose mode only reports the initial failure.
void acquireLicense(const FilePath& licenseManagerPath,
                    const std::string& retrySeconds,
                    RunProgramFunction runProgram,
                    LicenseAcquiredFunction onLicenseAcquired,
                    LicenseFailureFunction onLicenseFailure,
                    thread::ThreadsafeValue<LicenseState>* pLicenseState,
                    bool verbose = false);

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_ACTIVATION_REMOTE_HPP
