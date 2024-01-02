/*
 * DelegatedCredentialsGate.cpp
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

#include <server/gatekeeper/feature_gates/DelegatedCredentialsGate.hpp>

namespace rstudio {
namespace server {
namespace gatekeeper {

using namespace core::activation;

DelegatedCredentialsGate::DelegatedCredentialsGate()
   : FeatureGate(core::gatekeeper::DelegatedCredentials, "Delegated Credentials", LicenseTier::Enhanced)
{
   // empty
}

DelegatedCredentialsGate::~DelegatedCredentialsGate()
{
   // empty
}

/**
 * Read-only check that shouldn't be used externally unless you know what you're doing.
 * Use isFeatureAllowed() externally instead.
 *
 * @return true if feature is allowed
 */
bool DelegatedCredentialsGate::checkFeatureAllowed(const LicenseTier& tier) const
{
   return tier >= minimumRequiredTier_ || tier == LicenseTier::RSPLegacy;
}

} // namespace gatekeeper
} // namespace server
} // namespace rstudio
