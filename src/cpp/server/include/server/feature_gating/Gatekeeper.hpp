/*
 * Gatekeeper.hpp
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

#ifndef SERVER_GATEKEEPER_HPP
#define SERVER_GATEKEEPER_HPP

#include "TierFeatures.hpp"

#include <core/activation/LicenseState.hpp>

namespace rstudio {
namespace server {
namespace gatekeeper {

class LicenseInterface
{
 public:
   virtual ~LicenseInterface() {}

    virtual core::activation::LicenseTier getLicenseTier() = 0;
};

class Gatekeeper
{
 public:
   Gatekeeper();
   virtual ~Gatekeeper();

   std::string getLicenseTierFeatureString(TierFeature feature);
   bool isFeatureAllowed(TierFeature feature, bool logWarning);
   std::string getFeatureRestrictedWarning(TierFeature feature, core::activation::LicenseTier minimumRequiredTier);

 protected:
   std::unique_ptr<LicenseInterface> m_license;
};

} // namespace gatekeeper
} // namespace server
} // namespace rstudio

#endif // SERVER_GATEKEEPER_HPP
