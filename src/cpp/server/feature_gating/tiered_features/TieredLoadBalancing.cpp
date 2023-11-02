/*
 * TieredLoadBalancing.cpp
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

#include <server/feature_gating/tiered_features/TieredLoadBalancing.hpp>

namespace rstudio {
namespace server {
namespace gatekeeper {

using namespace core::activation;

TieredLoadBalancing::TieredLoadBalancing()
   : TieredFeature(server_core::gatekeeper::LoadBalancing, "Load Balancing", LicenseTier::Enhanced)
{
   // empty
}

TieredLoadBalancing::~TieredLoadBalancing()
{
   // empty
}

bool TieredLoadBalancing::isFeatureAllowed(const LicenseTier& tier, bool logWarning)
{
   // isFeatureAllowed is an optional. Check if we've set it already,
   // otherwise run the full check
   if (isFeatureAllowed_ != boost::none)
      return *isFeatureAllowed_;

   if (tier == LicenseTier::Basic)
   {
      isFeatureAllowed_ = false;
      if (logWarning)
         logFeatureRestrictedError(tier);
   }
   else
      isFeatureAllowed_ = true;


   return isFeatureAllowed_.get();
}

bool TieredLoadBalancing::isFeatureAllowed(const LicenseTier& tier, core::Error* pError)
{
   if (isFeatureAllowed_ != boost::none)
      return *isFeatureAllowed_;

   if (tier == LicenseTier::Basic)
   {
      isFeatureAllowed_ = false;
      *pError = getError(tier);
   }
   else
      isFeatureAllowed_ = true;

   return isFeatureAllowed_.get();
}

std::string TieredLoadBalancing::disableFeatureInstructions() const
{
   return TieredFeature::disableFeatureInstructions("load-balancing-enabled", "0", "rserver.conf");
}

} // namespace gatekeeper
} // namespace server
} // namespace rstudio
