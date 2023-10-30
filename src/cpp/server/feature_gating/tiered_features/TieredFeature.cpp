/*
 * TieredFeature.cpp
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

#include <server/feature_gating/tiered_features/TieredFeature.hpp>

namespace rstudio {
namespace server {
namespace gatekeeper {

using namespace core::activation;

std::string TieredFeature::disableFeatureInstructions(std::string featureFlag,
                                                      std::string disabledValue,
                                                      std::string configFile) const
{
   return featureFlag.empty() ?  "" : "To disable this feature, set " + featureFlag + " to " +
                                      disabledValue + " in " + configFile + ".";
}

std::string TieredFeature::disableFeatureInstructions() const
{
   return disableFeatureInstructions("", "", "");
}

std::string TieredFeature::getName() const
{
   return name_;
}

LicenseTier TieredFeature::getMinimumRequiredTier() const
{
   return minimumRequiredTier_;
}

bool TieredFeature::isFeatureAllowed(const LicenseTier& tier)
{
   // isFeatureAllowed is an optional. Check if we've set it already,
   // otherwise run the full check
   if (isFeatureAllowed_ != boost::none)
      return *isFeatureAllowed_;

   if (tier < minimumRequiredTier_)
      isFeatureAllowed_ = false;
   else
      isFeatureAllowed_ = true;

   logFeatureRestrictedWarning(tier);

   return isFeatureAllowed_.get();
}

std::string TieredFeature::getFeatureRestrictedWarning(const LicenseTier& tier) const
{
   return "The " + name_ + " feature requires a " +
          core::activation::getLicenseTierString(minimumRequiredTier_) +
          " license and Workbench is currently configured with a(n) " +
          core::activation::getLicenseTierString(tier) + " license. This feature has been"
          " disabled. Please contact Posit Customer Success to upgrade your license. " +
          disableFeatureInstructions();
}

void TieredFeature::logFeatureRestrictedWarning(const LicenseTier& tier, bool forceLogging)
{
   if (!warningLogged_ || forceLogging)
   {
      LOG_WARNING_MESSAGE(getFeatureRestrictedWarning(tier));
      warningLogged_ = true;
   }
}

} // namespace gatekeeper
} // namespace server
} // namespace rstudio
