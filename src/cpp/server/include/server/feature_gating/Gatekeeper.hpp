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

#include <core/feature_gating/TierFeatures.hpp>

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

// singleton
class Gatekeeper;
Gatekeeper& gatekeeper();

class Gatekeeper : boost::noncopyable
{
 public:
   virtual ~Gatekeeper();

   std::string getFeatureRestrictedWarning(const core::gatekeeper::TierFeature& feature) const;
   std::string getSimpleFeatureRestrictedText(const core::gatekeeper::TierFeature& feature) const;
   std::string getLicenseTierFeatureString(const core::gatekeeper::TierFeature& feature) const;
   bool isFeatureAllowed(const core::gatekeeper::TierFeature& feature, bool logWarning);
   bool isFeatureAllowed(const core::gatekeeper::TierFeature& feature, core::Error* pError);

 protected:
   Gatekeeper();
   friend Gatekeeper& gatekeeper();

   std::unique_ptr<LicenseInterface> pLicense_;

   std::unordered_map<core::gatekeeper::TierFeature, std::shared_ptr<TieredFeature>> tieredFeatures_;
   boost::mutex mutex_;
};

} // namespace gatekeeper
} // namespace server
} // namespace rstudio

#endif // SERVER_GATEKEEPER_HPP
