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
#include <core/gatekeeper/FeatureGating.hpp>
#include <core/gatekeeper/Gatekeeper.hpp>

namespace rstudio {
namespace core {
namespace gatekeeper {

namespace {
Gatekeeper s_gatekeeper;
}

namespace temporary {
// Temporary function for setting the license edition until we have test files
void setLicenseEdition(const activation::LicenseEdition& licenseEdition)
{
   core::activation::setLicenseEdition(std::to_string(licenseEdition));
}
}

// Return warning message about invalid license edition
std::string getLicenseEditionWarning(activation::EditionFeature featureName, activation::LicenseEdition minimumRequiredEdition)
{
   return s_gatekeeper.getFeatureRestrictedWarning(featureName, minimumRequiredEdition);
}

// Logs a warning if the feature isn't allowed and returns whether or not the feature is allowed
bool isFeatureAllowed(activation::EditionFeature feature, bool logWarning)
{
   return s_gatekeeper.isFeatureAllowed(feature, logWarning);
}

} // namespace gatekeeper
} // namespace core
} // namespace rstudio
