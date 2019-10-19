/*
 * ActivationSystem.hpp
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

#ifndef ACTIVATION_SYSTEM_HPP
#define ACTIVATION_SYSTEM_HPP

#include <shared_core/FilePath.hpp>
#include <core/StringUtils.hpp>
#include <core/activation/LicenseError.hpp>

namespace rstudio {
namespace activation {

#ifndef _WIN32
   typedef unsigned int uint32_t;
   typedef char PLATFORM_CHAR;
   typedef std::string PLATFORM_STR;
#else
   typedef wchar_t PLATFORM_CHAR;
   typedef std::wstring PLATFORM_STR;
#endif

// Send us SIGHUP when the parent process dies.
// Returns 0 on success, -1 on failure.
int setDeathSignal();

// Does user have sufficient privileges to invoke licensing APIs?
bool effectiveUserHasSufficientPriv();

// TA_USER or TA_SYSTEM licensing mode?
uint32_t licensingMode();

// Use "PLATFORM" variations when dealing with licensing APIs which use
// wstring/wchar_t on Windows, but utf8 on other platforms.
PLATFORM_STR utf8ToPlatform(const std::string& value,
                            const std::string& context = std::string());

std::string platformToUtf8(const PLATFORM_STR& value);

// Get LICENSE_MANAGER_VERIFY_CONFIG interpreted for current platform
// If create==true, creates the parent folder of the VERIFY file
core::FilePath adminVerifyConfigPath(bool create);

} // namespace activation
} // namespace rstudio

#endif // ACTIVATION_SYSTEM_HPP
