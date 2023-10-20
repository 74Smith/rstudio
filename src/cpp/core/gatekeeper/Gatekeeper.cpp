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
#include <core/gatekeeper/Gatekeeper.hpp>

namespace rstudio {
namespace core {
namespace gatekeeper {

using namespace activation;

class LicenseImpl : public LicenseInterface
{
 public:
   LicenseImpl() {};
   ~LicenseImpl() override {};

   LicenseEdition getLicenseEdition() override {
      LicenseEdition edition;
      activation::getLicenseEdition(&edition);

      return edition;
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

std::string Gatekeeper::getLicenseEditionFeatureString(EditionFeature feature)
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

bool Gatekeeper::isFeatureAllowed(EditionFeature feature, bool logWarning)
{
   LicenseEdition edition = m_license->getLicenseEdition();

   bool allowed = true;
   LicenseEdition minimumRequiredEdition;
   switch (feature)
   {
      case Auditing:
      case Auditing_RConsole:
      case Auditing_RSessions:
         if (edition < LicenseEdition::Standard)
         {
            minimumRequiredEdition = LicenseEdition::Standard;
            allowed = false;
         }
         break;
      case LoadBalancing:
         if (edition == LicenseEdition::Basic)
         {
            minimumRequiredEdition = LicenseEdition::Standard;
            allowed = false;
         }
         break;
      case Graphite:
      case Monitoring:
         if (edition < LicenseEdition::Standard)
         {
            minimumRequiredEdition = LicenseEdition::Standard;
            allowed = false;
         }
         break;
      default:
         return true;
   }
   if (!allowed && logWarning)
      LOG_WARNING_MESSAGE(getFeatureRestrictedWarning(feature, minimumRequiredEdition));
   return allowed;
}

std::string Gatekeeper::getFeatureRestrictedWarning(
    EditionFeature feature, LicenseEdition minimumRequiredEdition)
{
   return "The " + getLicenseEditionFeatureString(feature) + " feature requires a " +
          getLicenseEditionString(minimumRequiredEdition) + " license," + " and you are currently" +
          " using a " + getLicenseEditionString(m_license->getLicenseEdition()) + " license. This feature has been disabled. " +
          "Please contact Posit Support to upgrade your license.";
}

} // namespace gatekeeper
} // namespace core
} // namespace rstudio
