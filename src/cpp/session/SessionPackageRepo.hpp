/*
 * SessionPackageRepo.hpp
 *
 * Copyright (C) 2024 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef SESSION_PACKAGE_REPO
#define SESSION_PACKAGE_REPO

#include <string>

namespace rstudio {
namespace session {

static constexpr const char* kGenericP3MRepo = "https://packagemanager.posit.co/cran/latest/";

/**
 * @brief Returns the appropriate Public Package Manager (P3M) repository URL for serving binary 
 * packages.
 * 
 * For Windows and MacOS, the generic P3M repository URL is returned, which will deliver binary
 * packages. If Linux is detected, determines the appropriate P3M repo URL by detecting the
 * underlying OS.
 * 
 * The Linux distribution details are read from the /etc/os-release file, and the appropriate P3M
 * repository URL is returned based on the distribution details. If the distribution details cannot
 * be determined, or do not correspond to a known P3M repository, then the generic P3M repository
 * URL is returned, which will install packages from source.
 *
 * @return std::string The URL of the P3M repository.
 */
std:: string getP3MBinaryPackageRepo();

/**
 * @brief Returns the appropriate Public Package Manager (P3M) repository based on the provided
 * linuxName. 
 * 
 * If the provided linuxName cannot be mapped to a known P3M repository, the generic P3M repository
 * URL is returned.
 * 
 * @param linuxName The name of the Linux distribution.
 * @return std::string The URL of the P3M repository.
 */
std::string getP3MLinuxRepo(const std::string& linuxName);

/**
 * @brief Generates a Linux codename based on the provided distribution ID, version, and version
 * codename in a format suitable for use in a Public Package Manager repository URL.
 *
 * @param id The distribution ID (e.g., "debian", "ubuntu", "rhel", "sles", "opensuse").
 * @param version The version string of the distribution (e.g., "20.04", "8.3").
 * @param versionCodename The codename of the distribution version (e.g., "focal").
 * @return A string representing the constructed Linux distribution name.
 */
std::string getP3MLinuxCodename(const std::string& id,
                                const std::string& version,
                                const std::string& versionCodename);

/**
 * @brief Parses the content of an os-release file and returns the distribution ID, version, and
 * version codename.
 * 
 * @param content The content of the os-release file.
 * @return std::tuple<std::string, std::string, std::string> A tuple containing the distribution ID,
 * version, and version codename.
 */
std::tuple<std::string, std::string, std::string> parseOsReleaseContent(const std::string& content);

} // namespace session
} // namespace rstudio

#endif // SESSION_CRAN_DEFAULTS
