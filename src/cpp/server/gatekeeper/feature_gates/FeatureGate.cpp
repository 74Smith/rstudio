/*
 * FeatureGate.cpp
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

#include <server/gatekeeper/feature_gates/FeatureGate.hpp>

#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace gatekeeper {

using namespace core::activation;

std::string FeatureGate::disableFeatureInstructions(std::string featureFlag,
                                                      std::string disabledValue,
                                                      std::string configFile) const
{
   return featureFlag.empty() ?  "" : "To disable this feature, set " + featureFlag + " to " +
                                      disabledValue + " in " + configFile + ".";
}

std::string FeatureGate::disableFeatureInstructions() const
{
   return disableFeatureInstructions("", "", "");
}

std::string FeatureGate::getName() const
{
   return name_;
}

LicenseTier FeatureGate::getMinimumRequiredTier() const
{
   return minimumRequiredTier_;
}

bool FeatureGate::isFeatureAllowed(const LicenseTier& tier, bool logWarning)
{
   // isFeatureAllowed is an optional. Check if we've set it already,
   // otherwise run the full check
   if (isFeatureAllowed_ != boost::none)
   {
      if (!isFeatureAllowed_.get() && logWarning)
         logRestrictedWarning(tier);
      return isFeatureAllowed_.get();
   }

   if (checkFeatureAllowed(tier))
      isFeatureAllowed_ = true;
   else
   {
      isFeatureAllowed_ = false;
      if (logWarning)
         logRestrictedWarning(tier);
   }

   return isFeatureAllowed_.get();
}

bool FeatureGate::isFeatureAllowed(const LicenseTier& tier, core::Error* pError)
{
   if (isFeatureAllowed_ != boost::none)
   {
      if (!isFeatureAllowed_.get())
         *pError = getError(tier);
      return isFeatureAllowed_.get();
   }

   if (checkFeatureAllowed(tier))
      isFeatureAllowed_ = true;
   else
   {
      isFeatureAllowed_ = false;
      *pError = getError(tier);
   }

   return isFeatureAllowed_.get();
}

/**
 * Read-only check that shouldn't be used externally unless you know what you're doing.
 * Use isFeatureAllowed() externally instead.
 *
 * @return true if feature is allowed
 */
bool FeatureGate::checkFeatureAllowed(const LicenseTier& tier) const
{
   return tier >= minimumRequiredTier_;
}

std::string FeatureGate::getRestrictedText(const LicenseTier& tier) const
{
   return getSimpleRestrictedText(tier) +
          " This feature has been disabled."
          " For questions, please contact Posit Support."
          " To upgrade your license, please reach out to your dedicated Customer Success contact"
          " or email upgrade@posit.co. " +
          disableFeatureInstructions();
}

std::string FeatureGate::getSimpleRestrictedText(const LicenseTier& tier) const
{
   return "The " + name_ + " feature requires " +
          core::activation::getLicenseTierStringWithArticle(minimumRequiredTier_) +
          " license and Workbench is configured with " +
          core::activation::getLicenseTierStringWithArticle(tier) + " license.";
}

void FeatureGate::logRestrictedWarning(const LicenseTier& tier, bool forceLogging)
{
   if (!warningLogged_ || forceLogging)
   {
      LOG_WARNING_MESSAGE(getRestrictedText(tier));
      warningLogged_ = true;
   }
}

void FeatureGate::logRestrictedError(const LicenseTier& tier, bool forceLogging)
{
   if (!warningLogged_ || forceLogging)
   {
      LOG_ERROR_MESSAGE(getRestrictedText(tier));
      warningLogged_ = true;
   }
}

core::Error FeatureGate::getError(const LicenseTier& tier) const
{
   return core::Error(core::gatekeeper::errc::invalidLicenseCategory(),
                      core::gatekeeper::errc::InvalidLicense,
                      getRestrictedText(tier),
                      ERROR_LOCATION);
}

} // namespace gatekeeper
} // namespace server
} // namespace rstudio
