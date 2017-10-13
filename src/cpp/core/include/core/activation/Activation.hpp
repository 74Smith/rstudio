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

// function used to start and monitor a process (i.e. the license manager)
typedef boost::function<core::Error(
   const std::string& exe,
   const std::vector<std::string>& args,
   const system::ProcessOptions& options,
   const system::ProcessCallbacks& cb)> RunProgramFunction;

bool initialize(const LicenseManager& licenseManager, bool userspace);

bool allowProductUsage(int gracePeriodDays);

std::string currentLicenseStateMessage(int gracePeriodDays, int warningWindowDays);

LicenseState parseLicenseState(const std::string& output);

bool updateLicenseState(const LicenseManager& licenseManager);

void setLicenseExpired();

void acquireLicense(const LicenseManager& licenseManager,
                    const std::string& retrySeconds,
                    RunProgramFunction runProgram);

std::string licenseStatus(LicenseManager& licenseManager);

namespace util {

// Helper for running a license-manager command
core::Error runLicenseManagerCommand(const LicenseManager& licenseManager,
                                     const std::string& command,
                                     bool userspace,
                                     core::system::ProcessResult* pResult);
} // namespace util

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_ACTIVATION_HPP
