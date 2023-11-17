/*
 * TieredDatabricks.cpp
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

#include <server/feature_gating/tiered_features/TieredDatabricks.hpp>

namespace rstudio {
namespace server {
namespace gatekeeper {

using namespace core::activation;

TieredDatabricks::TieredDatabricks()
   : TieredFeature(core::gatekeeper::Databricks, "Databricks", LicenseTier::Enhanced)
{
   // empty
}

TieredDatabricks::~TieredDatabricks()
{
   // empty
}

std::string TieredDatabricks::disableFeatureInstructions() const
{
   return TieredFeature::disableFeatureInstructions("databricks-enabled", "0", "rsession.conf");
}

} // namespace gatekeeper
} // namespace server
} // namespace rstudio
