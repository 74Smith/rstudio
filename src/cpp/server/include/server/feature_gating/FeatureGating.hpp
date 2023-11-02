/*
 * FeatureGating.hpp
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

#ifndef SERVER_FEATURE_GATING_HPP
#define SERVER_FEATURE_GATING_HPP

#include <core/activation/LicenseState.hpp>

#include <shared_core/Error.hpp>

#include <server_core/feature_gating/TierFeatures.hpp>

namespace rstudio {
namespace server {
namespace gatekeeper {

namespace temporary {
// Temporary function for setting the license tier until we have test files
void setLicenseTier(const core::activation::LicenseTier& licenseTier);
}

// Return warning message about invalid license tier
std::string getLicenseTierWarning(server_core::gatekeeper::TierFeature featureName, core::activation::LicenseTier minimumRequiredTier);

// Logs a warning if the feature isn't allowed and returns whether or not the feature is allowed
bool isFeatureAllowed(server_core::gatekeeper::TierFeature feature, bool logWarning = true);
bool isFeatureAllowed(server_core::gatekeeper::TierFeature feature, core::Error* pError);

core::Error initialize();

} // namespace gatekeeper
} // namespace server
} // namespace rstudio

#endif // SERVER_FEATURE_GATING_HPP
