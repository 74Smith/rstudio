/*
 * NssConfig.hpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

#ifndef NSS_CONFIG
#define NSS_CONFIG

#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace user_service {
namespace nss {

static constexpr const char* kNssDefaultAdminTokenPath = "/etc/rstudio/admin-token";
static constexpr const char* kNssDefaultUserTokenPath = "/etc/rstudio/user-token";
static constexpr const char* kNssAdminTokenName = "nss-admin-token";
static constexpr const char* kNssUserTokenName = "nss-user-token";

struct NssConfig
{
   std::string serverAddress;
   std::string adminTokenPath;
   std::string userTokenPath;
   bool verifyCerts;
};

/**
 * Validates the given nsswitch configuration and returns
 * an error if it is invalid.
 *
 * @param config The nsswitch configuration to validate.
 *
 * @return An Error object representing any validation errors
 * encountered, or Success if the configuration is valid.
 */
core::Error validateNsswitchConfig(const std::string& config);

/**
 * Validates the given workbench configuration and returns an
 * error if it is invalid.
 *
 * @param config The workbench configuration to validate.
 *
 * @return An Error object representing any validation errors
 * encountered, or Success if the configuration is valid.
 */
core::Error validateWorkbenchConfig(const std::string& config);

/**
 * Validates the given workbench configuration and returns an
 * error if it is invalid.
 *
 * @param config The workbench configuration to validate.
 * @param pNssConfig A pointer to an NssConfig object to
 * populate with the parsed configuration.
 *
 * @return An Error object representing any validation errors
 * encountered, or Success if the configuration is valid.
 */
core::Error validateWorkbenchConfig(const std::string& config,
                                    NssConfig* pNssConfig);

} // namespace nss
} // namespace user_service
} // namespace server
} // namespace rstudio

#endif // NSS_CONFIG
