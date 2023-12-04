/*
 * DelegatedCredentialsGate.hpp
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

#ifndef SERVER_DELEGATED_CREDENTIALS_GATE_HPP
#define SERVER_DELEGATED_CREDENTIALS_GATE_HPP

#include "FeatureGate.hpp"

namespace rstudio {
namespace server {
namespace gatekeeper {

class DelegatedCredentialsGate : public FeatureGate
{
public:
   DelegatedCredentialsGate();
   virtual ~DelegatedCredentialsGate();

   virtual bool checkFeatureAllowed(const LicenseTier& tier) const override;
};

} // namespace gatekeeper
} // namespace server
} // namespace rstudio

#endif // SERVER_DELEGATED_CREDENTIALS_GATE_HPP
