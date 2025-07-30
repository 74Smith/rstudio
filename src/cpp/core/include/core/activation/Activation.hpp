/*
 * Activation.hpp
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

#ifndef CORE_ACTIVATION_HPP
#define CORE_ACTIVATION_HPP

#include <core/json/JsonRpc.hpp>
#include <core/activation/LicenseState.hpp>
#include <core/activation/LicenseManager.hpp>
#include <core/system/Process.hpp>

namespace rstudio {
namespace core {
namespace activation {

// Function used to start and monitor a process (i.e. the license manager). This is used
// for remote (license-server) based licensing in order to monitor for lease renewal failure.
typedef boost::function<core::Error(
   const std::string& exe,
   const std::vector<std::string>& args,
   const system::ProcessOptions& options,
   const system::ProcessCallbacks& cb)> RunProgramFunction;

typedef boost::function<void()> LicenseAcquiredFunction;
typedef boost::function<void(const Error&)> LicenseFailureFunction;

// Does current license state allow product usage (local or remote modes)?
// Optionally returns result code of last license-state report.
bool allowProductUsage(int gracePeriodDays, LicError* pLicError = nullptr);

// To whom does the current license belong (if known)?
std::string licensee();

// Invokes "license-manager verify", parses the result, and updates the cached license state.
// This is for local (product-key) licenses.
bool updateLicenseState(const LicenseManager& licenseManager);

// Set the cached license state to "not valid".
void setLicenseExpired();

// Acquire remote license lease (floating license), and monitor for changes in license status,
// such as when attempt to renew the lease fails.
void acquireLicense(const LicenseManager& licenseManager,
                    const std::string& retrySeconds,
                    RunProgramFunction runProgram,
                    LicenseAcquiredFunction onLicenseAcquired = LicenseAcquiredFunction(),
                    LicenseFailureFunction onLicenseFailure = LicenseFailureFunction());

// Did acquireLicense receive a response from License Server?
bool leaseResponse();

// Obtain a one-line alert message for current license state; empty string if nothing
// to alert user about wrt to license state. Example would be if license or trial is
// expiring soon. If "includeNonAlert" is true, then non-warning states are also returned.
std::string currentLicenseStateMessage(int gracePeriodDays, int warningWindowDays, bool includeNonAlert = false);

// Returns the current status string of the license without the annotations in currentLicenseStateMessage
std::string state();

// Returns the number of days left before the license expires (or 0 if expired)
int daysLeft();

// Get number of allowed concurrent active users for this license
uint32_t users();

// Get number of allowed concurrent active sessions for this license
uint32_t sessions();

// Get number of nodes allowed in cluster for this license
int nodes(); 

// Returns whether or not usage of the Job Launcher is allowed
bool launcherEnabled(int gracePeriodDays);

// Returns the license tier as a string
std::string getLicenseTierString(LicenseTier tier);

// Returns the license tier as a string with a matching a/an indefinite article prepended
std::string getLicenseTierStringWithArticle(LicenseTier tier);

// Returns the license tier
void getLicenseTier(LicenseTier* pLicenseTier);

// Is the license a legacy license with no tier?
bool isLegacyLicense();

// Returns the date of license expiry.
boost::posix_time::ptime expiration();

// Gets a base16 encoded SHA256sum of the product key, if available.
// Returns an empty string if no product key is available.
std::string getProductKeyHash();

// True if the license is a trial license.
bool isTrialLicense();

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_ACTIVATION_HPP
