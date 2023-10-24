/*
 * Gatekeeper.cpp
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

namespace rstudio {
namespace server {
namespace gatekeeper {

using namespace core::activation;

class LicenseImpl : public LicenseInterface
{
 public:
   LicenseImpl() {};
   ~LicenseImpl() override {};

   LicenseTier getLicenseTier() override {
      LicenseTier tier;
      core::activation::getLicenseTier(&tier);

      return tier;
   }
};

Gatekeeper::Gatekeeper()
  : m_license(std::unique_ptr<LicenseImpl>(new LicenseImpl()))
{
   // empty
}

Gatekeeper::~Gatekeeper()
{
   // empty
}

std::string Gatekeeper::getLicenseTierFeatureString(TierFeature feature)
{
   switch(feature)
   {
      case Auditing:
         return "auditing";
      case Auditing_RConsole:
         return "auditing R console";
      case Auditing_RSessions:
         return "auditing R sessions";
      case Graphite:
         return "graphite";
      case LoadBalancing:
         return "load-balancing";
      case Monitoring:
         return "monitoring";

      default:
         return "Unknown";
   }
}

bool Gatekeeper::isFeatureAllowed(TierFeature feature, bool logWarning)
{
   LicenseTier tier = m_license->getLicenseTier();

   bool allowed = true;
   LicenseTier minimumRequiredTier;
   switch (feature)
   {
      case Auditing:
      case Auditing_RConsole:
      case Auditing_RSessions:
         if (tier < LicenseTier::Enhanced)
         {
            minimumRequiredTier = LicenseTier::Enhanced;
            allowed = false;
         }
         break;
      case LoadBalancing:
         if (tier == LicenseTier::Basic)
         {
            minimumRequiredTier = LicenseTier::Enhanced;
            allowed = false;
         }
         break;
      case Graphite:
      case Monitoring:
         if (tier < LicenseTier::Enhanced)
         {
            minimumRequiredTier = LicenseTier::Enhanced;
            allowed = false;
         }
         break;
      default:
         return true;
   }
   if (!allowed && logWarning)
      LOG_WARNING_MESSAGE(getFeatureRestrictedWarning(feature, minimumRequiredTier));
   return allowed;
}

std::string Gatekeeper::getFeatureRestrictedWarning(
        TierFeature feature, LicenseTier minimumRequiredTier)
{
   return "The " + getLicenseTierFeatureString(feature) + " feature requires a " +
         getLicenseTierString(minimumRequiredTier) + " license " + " and Workbench is currently" +
         " configured with a(n) " + getLicenseTierString(m_license->getLicenseTier()) + " license. This feature has been disabled. " +
          "Please contact Posit Customer Success to upgrade your license.";
}

} // namespace gatekeeper
} // namespace server
} // namespace rstudio
