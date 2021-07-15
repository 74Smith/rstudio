/*
 * Util.hpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#ifndef LAUNCHER_IMPLS_UTIL_HPP
#define LAUNCHER_IMPLS_UTIL_HPP

#include <string>

#include <core/ConfigProfile.hpp>
#include <core/system/PosixSystem.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

std::string getConfigFileOption(int argc, char * const argv[]);

std::vector<rstudio::core::ConfigProfile::Level>
createUserProfileLevels(const std::vector<std::string>& groups,
                        const std::string& userName);

std::vector<std::string> getUserGroups(const rstudio::core::ConfigProfile& profile,
                                       const core::system::User& user);

} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_UTIL_HPP


