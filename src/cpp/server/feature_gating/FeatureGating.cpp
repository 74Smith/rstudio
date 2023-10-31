/*
 * FeatureGating.cpp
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

#include <core/activation/Activation.hpp>

#include <server/feature_gating/Gatekeeper.hpp>
#include <server/session/ServerSessionRpc.hpp>

namespace rstudio {
namespace server {
namespace gatekeeper {

namespace {
Gatekeeper s_gatekeeper;
}

namespace temporary {
// Temporary function for setting the license tier until we have test files
void setLicenseTier(const core::activation::LicenseTier& licenseTier)
{
   core::activation::setLicenseTier(std::to_string(licenseTier));
}
}

// Return warning message about invalid license tier
std::string getLicenseTierWarning(TierFeature featureName)
{
   return s_gatekeeper.getFeatureRestrictedWarning(featureName);
}

// Logs a warning if the feature isn't allowed and returns whether or not the feature is allowed
bool isFeatureAllowed(TierFeature feature, bool logWarning)
{
   return s_gatekeeper.isFeatureAllowed(feature, logWarning);
}

bool isFeatureAllowed(TierFeature feature, core::Error* pError) 
{
   return s_gatekeeper.isFeatureAllowed(feature, pError);
}

core::Error initialize()
{
   // empty for now. Will populate as feature gates are added
   return core::Success();
}

} // namespace gatekeeper
} // namespace server
} // namespace rstudio
