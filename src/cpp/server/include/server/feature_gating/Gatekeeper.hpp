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

#include <unordered_map>

#include <core/activation/LicenseState.hpp>

#include <server_core/feature_gating/TierFeatures.hpp>

#include <server/feature_gating/tiered_features/TieredFeature.hpp>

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

   std::string getFeatureRestrictedWarning(const server_core::gatekeeper::TierFeature& feature) const;
   std::string getLicenseTierFeatureString(const server_core::gatekeeper::TierFeature& feature) const;
   bool isFeatureAllowed(const server_core::gatekeeper::TierFeature& feature, bool logWarning) const;
   bool isFeatureAllowed(const server_core::gatekeeper::TierFeature& feature, core::Error* pError) const;

 protected:
   std::unique_ptr<LicenseInterface> pLicense_;

   std::unordered_map<server_core::gatekeeper::TierFeature, std::shared_ptr<TieredFeature>> tieredFeatures_;
};

} // namespace gatekeeper
} // namespace server
} // namespace rstudio

#endif // SERVER_GATEKEEPER_HPP
