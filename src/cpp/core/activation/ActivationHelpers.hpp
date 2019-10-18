/*
 * ActivationHelpers.hpp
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

#ifndef CORE_ACTIVATION_HELPERS_HPP
#define CORE_ACTIVATION_HELPERS_HPP

#include <core/activation/LicenseState.hpp>
#include <core/activation/LicenseManager.hpp>
#include <shared_core/Error.hpp>
#include <core/system/Process.hpp>
#include <shared_core/json/Json.hpp>

namespace rstudio {
namespace core {
namespace activation {

LicenseState parseLicenseState(const std::string& output);

// Helper for running a license-manager command
core::Error runLicenseManagerCommand(const LicenseManager& licenseManager,
                                     const std::string& command,
                                     const std::vector<std::string>& args,
                                     bool logStdErr,
                                     core::system::ProcessResult* pResult);

core::Error validateMessage(const std::string& message, json::Object* pJsonObject);

} // namespace activation
} // namespace core
} // namespace rstudio

#endif // CORE_ACTIVATION_HELPERS_HPP
