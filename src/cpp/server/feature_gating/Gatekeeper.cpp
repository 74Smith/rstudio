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

#include <core/Thread.hpp>
#include <core/activation/Activation.hpp>

#include <server/feature_gating/Gatekeeper.hpp>
#include <server/feature_gating/tiered_features/TieredAuditRConsole.hpp>
#include <server/feature_gating/tiered_features/TieredAuditRSessions.hpp>
#include <server/feature_gating/tiered_features/TieredDatabricks.hpp>
#include <server/feature_gating/tiered_features/TieredDelegatedCredentials.hpp>
#include <server/feature_gating/tiered_features/TieredGraphite.hpp>
#include <server/feature_gating/tiered_features/TieredLoadBalancing.hpp>
#include <server/feature_gating/tiered_features/TieredMonitor.hpp>
#include <server/feature_gating/tiered_features/TieredOffHostExecution.hpp>

namespace rstudio {
namespace server {
namespace gatekeeper {

using namespace core::activation;
using namespace core::gatekeeper;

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

// singleton
Gatekeeper& gatekeeper()
{
   static Gatekeeper gatekeeper;
   return gatekeeper;
}

Gatekeeper::Gatekeeper()
  : pLicense_(std::unique_ptr<LicenseImpl>(new LicenseImpl())),
    tieredFeatures_(),
    mutex_()
{
   tieredFeatures_[Auditing_RConsole] = std::shared_ptr<TieredFeature>(new TieredAuditRConsole());
   tieredFeatures_[Auditing_RSessions] = std::shared_ptr<TieredFeature>(new TieredAuditRSessions());
   tieredFeatures_[Databricks] = std::shared_ptr<TieredFeature>(new TieredDatabricks());
   tieredFeatures_[DelegatedCredentials] = std::shared_ptr<TieredFeature>(new TieredDelegatedCredentials());
   tieredFeatures_[Graphite] = std::shared_ptr<TieredFeature>(new TieredGraphite());
   tieredFeatures_[LoadBalancing] = std::shared_ptr<TieredFeature>(new TieredLoadBalancing());
   tieredFeatures_[Monitoring] = std::shared_ptr<TieredFeature>(new TieredMonitor());
   tieredFeatures_[OffHostExecution] = std::shared_ptr<TieredFeature>(new TieredOffHostExecution());
}

Gatekeeper::~Gatekeeper()
{
   // empty
}

std::string Gatekeeper::getFeatureRestrictedWarning(const TierFeature& feature) const
{
   LicenseTier tier = pLicense_->getLicenseTier();

   try {
      return tieredFeatures_.at(feature)->getFeatureRestrictedText(tier);
   } catch (...) {
      return "Unknown Feature";
   }
}

std::string Gatekeeper::getSimpleFeatureRestrictedText(const core::gatekeeper::TierFeature& feature) const
{
   LicenseTier tier = pLicense_->getLicenseTier();

   try {
      return tieredFeatures_.at(feature)->getSimpleFeatureRestrictedText(tier);
   }
   catch(...) {
      return "Unknown Feature";
   }
}

std::string Gatekeeper::getLicenseTierFeatureString(const TierFeature& feature) const
{
   try {
      return tieredFeatures_.at(feature)->getName();
   } catch (...) {
      return "Unknown Feature";
   }
}

bool Gatekeeper::isFeatureAllowed(const TierFeature& feature, bool logWarning)
{
   boost::mutex::scoped_lock lock(mutex_);

   LicenseTier tier = pLicense_->getLicenseTier();

   try {
      return tieredFeatures_.at(feature)->isFeatureAllowed(tier, logWarning);
   } catch (...) {
      return true;
   }
}

bool Gatekeeper::isFeatureAllowed(const TierFeature& feature, core::Error* pError)
{
   boost::mutex::scoped_lock lock(mutex_);

   LicenseTier tier = pLicense_->getLicenseTier();

   try {
      return tieredFeatures_.at(feature)->isFeatureAllowed(tier, pError);
   } catch (...) {
      return true;
   }
}

} // namespace gatekeeper
} // namespace server
} // namespace rstudio
