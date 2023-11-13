/*
 * TieredOffHostExecution.cpp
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

#include <server/feature_gating/tiered_features/TieredOffHostExecution.hpp>

namespace rstudio {
namespace server {
namespace gatekeeper {

TieredOffHostExecution::TieredOffHostExecution()
   : TieredFeature(core::gatekeeper::OffHostExecution,
                   "Off-Host Execution",
                   LicenseTier::Advanced)
{
   // empty
}
std::string TieredOffHostExecution::getFeatureRestrictedText(const LicenseTier& tier) const
{
   return name_ + " of jobs and/or sessions requires a(n) " +
          core::activation::getLicenseTierString(minimumRequiredTier_) +
          " license and Workbench is configured with a(n) " +
          core::activation::getLicenseTierString(tier) + " license."
          " For questions, please contact Posit Support."
          " To upgrade your license, please contact your Customer Success account manager."
          " To resolve this error, please remove all non-local clusters from launcher.conf.";
}

} // namespace gatekeeper
} // namespace server
} // namespace rstudio