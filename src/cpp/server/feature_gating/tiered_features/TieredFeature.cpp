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

#include <shared_core/Error.hpp>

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

bool TieredFeature::isFeatureAllowed(const LicenseTier& tier, bool logWarning)
{
   // isFeatureAllowed is an optional. Check if we've set it already,
   // otherwise run the full check
   if (isFeatureAllowed_ != boost::none)
      return isFeatureAllowed_.get();

   if (tier < minimumRequiredTier_)
   {
      isFeatureAllowed_ = false;
      if (logWarning)
         logFeatureRestrictedWarning(tier);
   }
   else
      isFeatureAllowed_ = true;

   return isFeatureAllowed_.get();
}

bool TieredFeature::isFeatureAllowed(const LicenseTier& tier, core::Error* pError)
{
   if (isFeatureAllowed_ != boost::none)
   {
      if (!*isFeatureAllowed_)
         *pError = getError(tier);
      return *isFeatureAllowed_;
   }

   if (tier < minimumRequiredTier_)
   {
      isFeatureAllowed_ = false;
      *pError = getError(tier);
   }
   else
      isFeatureAllowed_ = true;

   return isFeatureAllowed_.get();
}

std::string TieredFeature::getFeatureRestrictedText(const LicenseTier& tier) const
{
   return getSimpleFeatureRestrictedText(tier) +
          " This feature has been disabled."
          " For questions, please contact Posit Support."
          " To upgrade your license, please reach out to your dedicated Customer Success contact"
          " or email upgrade@posit.co. " +
          disableFeatureInstructions();
}

std::string TieredFeature::getSimpleFeatureRestrictedText(const LicenseTier& tier) const
{
   return "The " + name_ + " feature requires " +
          core::activation::getLicenseTierStringWithArticle(minimumRequiredTier_) +
          " license and Workbench is configured with " +
          core::activation::getLicenseTierStringWithArticle(tier) + " license.";
}

void TieredFeature::logFeatureRestrictedWarning(const LicenseTier& tier, bool forceLogging)
{
   if (!warningLogged_ || forceLogging)
   {
      LOG_WARNING_MESSAGE(getFeatureRestrictedText(tier));
      warningLogged_ = true;
   }
}

void TieredFeature::logFeatureRestrictedError(const LicenseTier& tier, bool forceLogging)
{
   if (!warningLogged_ || forceLogging)
   {
      LOG_ERROR_MESSAGE(getFeatureRestrictedText(tier));
      warningLogged_ = true;
   }
}

core::Error TieredFeature::getError(const LicenseTier& tier) const
{
   return core::Error(core::gatekeeper::errc::invalidLicenseCategory(),
                      core::gatekeeper::errc::InvalidLicense,
                      getFeatureRestrictedText(tier),
                      ERROR_LOCATION);
}

} // namespace gatekeeper
} // namespace server
} // namespace rstudio
