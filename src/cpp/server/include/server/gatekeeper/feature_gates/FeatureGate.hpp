/*

 * FeatureGate.hpp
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

#ifndef SERVER_FEATURE_GATE_HPP
#define SERVER_FEATURE_GATE_HPP

#include <boost/optional.hpp>

#include <core/activation/Activation.hpp>

#include <core/gatekeeper/GateFeatures.hpp>

namespace rstudio {
namespace server {
namespace gatekeeper {

using namespace core::activation;
class FeatureGate
{
public:
   virtual ~FeatureGate() {}

   std::string disableFeatureInstructions(std::string featureFlag,
                                          std::string disabledValue,
                                          std::string configFile) const;
   virtual std::string disableFeatureInstructions() const;

   virtual std::string getName() const;
   virtual LicenseTier getMinimumRequiredTier() const;

   virtual bool isFeatureAllowed(const LicenseTier& tier, bool logWarning = true);
   virtual bool isFeatureAllowed(const LicenseTier& tier, core::Error* pError);
   virtual bool checkFeatureAllowed(const LicenseTier& tier) const;

   virtual std::string getRestrictedText(const LicenseTier& tier) const;
   virtual std::string getSimpleRestrictedText(const LicenseTier& tier) const;
   virtual void logRestrictedWarning(const LicenseTier& tier, bool forceLogging = false);
   virtual void logRestrictedError(const LicenseTier& tier, bool forceLogging = false);

protected:
   FeatureGate(core::gatekeeper::Feature feature, std::string name, LicenseTier minRequiredTier)
      : feature_(feature),
        name_(name),
        minimumRequiredTier_(minRequiredTier),
        isFeatureAllowed_(),
        warningLogged_(false)
   {}

   core::Error getError(const LicenseTier& tier) const;

   core::gatekeeper::Feature feature_;
   std::string name_;
   LicenseTier minimumRequiredTier_;

   boost::optional<bool> isFeatureAllowed_;
   bool warningLogged_;
};

} // namespace gatekeeper
} // namespace server
} // namespace rstudio

#endif // SERVER_FEATURE_GATE_HPP
