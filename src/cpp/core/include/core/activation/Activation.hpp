/*
 * Activation.hpp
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

// Invokes "license-manager initialize --userspace". Call at least once when product is
// starting up in local or remote license modes.
core::Error initialize(const LicenseManager& licenseManager, bool userspace);

// Invokes "license-manager license-server <server-hostname-or-ip>
core::Error setLicenseServer(const LicenseManager& licenseManager);

// Does current license state allow product usage (local or remote modes)?
bool allowProductUsage(int gracePeriodDays);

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
                    RunProgramFunction runProgram);
                    
// Did acquireLicense receive a response from License Server?
bool leaseResponse();

// Obtain a one-line alert message for current license state; empty string if nothing
// to alert user about wrt to license state. Example would be if license or trial is
// expiring soon.
std::string currentLicenseStateMessage(int gracePeriodDays, int warningWindowDays);

// Obtain brief status description of current license mode.
std::string licenseStatus(LicenseManager& licenseManager);

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_ACTIVATION_HPP
