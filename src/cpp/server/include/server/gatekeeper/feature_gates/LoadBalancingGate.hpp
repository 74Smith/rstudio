/*
 * LoadBalancingGate.hpp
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

#ifndef SERVER_LOAD_BALANCING_GATE_HPP
#define SERVER_LOAD_BALANCING_GATE_HPP

#include "FeatureGate.hpp"

namespace rstudio {
namespace server {
namespace gatekeeper {

class LoadBalancingGate : public FeatureGate
{
public:
   LoadBalancingGate();
   virtual ~LoadBalancingGate();

   virtual bool isFeatureAllowed(const core::activation::LicenseTier& tier,
                                 bool logWarning = true) override;
   virtual bool isFeatureAllowed(const core::activation::LicenseTier& tier,
                                 core::Error* pError) override;

   virtual std::string disableFeatureInstructions() const override;
};

} // namespace gatekeeper
} // namespace server
} // namespace rstudio

#endif // SERVER_LOAD_BALANCING_GATE_HPP
