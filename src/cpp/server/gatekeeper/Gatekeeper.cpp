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

#include <server/gatekeeper/Gatekeeper.hpp>
#include <server/gatekeeper/feature_gates/AuditedJobGate.hpp>
#include <server/gatekeeper/feature_gates/AuditRConsoleGate.hpp>
#include <server/gatekeeper/feature_gates/AuditRSessionsGate.hpp>
#include <server/gatekeeper/feature_gates/DatabricksGate.hpp>
#include <server/gatekeeper/feature_gates/DelegatedCredentialsGate.hpp>
#include <server/gatekeeper/feature_gates/GraphiteGate.hpp>
#include <server/gatekeeper/feature_gates/LoadBalancingGate.hpp>
#include <server/gatekeeper/feature_gates/MonitorGate.hpp>
#include <server/gatekeeper/feature_gates/OffHostExecutionGate.hpp>
#include <server/gatekeeper/feature_gates/WorkbenchApiGate.hpp>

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
    gates_(),
    mutex_()
{
   gates_[Audited_Jobs] = std::shared_ptr<FeatureGate>(new AuditedJobGate());
   gates_[Auditing_RConsole] = std::shared_ptr<FeatureGate>(new AuditRConsoleGate());
   gates_[Auditing_RSessions] = std::shared_ptr<FeatureGate>(new AuditRSessionsGate());
   gates_[Databricks] = std::shared_ptr<FeatureGate>(new DatabricksGate());
   gates_[DelegatedCredentials] = std::shared_ptr<FeatureGate>(new DelegatedCredentialsGate());
   gates_[Graphite] = std::shared_ptr<FeatureGate>(new GraphiteGate());
   gates_[LoadBalancing] = std::shared_ptr<FeatureGate>(new LoadBalancingGate());
   gates_[Monitoring] = std::shared_ptr<FeatureGate>(new MonitorGate());
   gates_[OffHostExecution] = std::shared_ptr<FeatureGate>(new OffHostExecutionGate());
   gates_[WorkbenchApi] = std::shared_ptr<FeatureGate>(new WorkbenchApiGate());
}

Gatekeeper::~Gatekeeper()
{
   // empty
}

std::string Gatekeeper::getSimpleFeatureRestrictedText(const core::gatekeeper::Feature& feature) const
{
   LicenseTier tier = pLicense_->getLicenseTier();

   try {
      return gates_.at(feature)->getSimpleRestrictedText(tier);
   }
   catch(...) {
      return "Unknown Feature";
   }
}

std::string Gatekeeper::getLicenseFeatureString(const Feature& feature) const
{
   try {
      return gates_.at(feature)->getName();
   } catch (...) {
      return "Unknown Feature";
   }
}

std::string Gatekeeper::getFeatureSetString(const LicenseTier tier) const
{
   std::vector<std::string> featureSet;
   for (auto& it : gates_) {
      std::string feature = it.second->getName() + ": ";
      feature += it.second->checkFeatureAllowed(tier) ? "yes" : "no";

      featureSet.push_back(feature);
   }

   // Sort alphabetically since tieredFeatures_ is unordered
   std::sort(featureSet.begin(), featureSet.end());

   // Add server activations
   if (tier != core::activation::RSPLegacy)
      featureSet.push_back(getServerActivationsString());

   return boost::join(featureSet, ", ");
}

bool Gatekeeper::isFeatureAllowed(const Feature& feature, bool logWarning)
{
   boost::mutex::scoped_lock lock(mutex_);
   LicenseTier tier = pLicense_->getLicenseTier();

   try {
      return gates_.at(feature)->isFeatureAllowed(tier, logWarning);
   } catch (...) {
      return true;
   }
}

bool Gatekeeper::isFeatureAllowed(const Feature& feature, core::Error* pError)
{
   boost::mutex::scoped_lock lock(mutex_);
   LicenseTier tier = pLicense_->getLicenseTier();

   try {
      return gates_.at(feature)->isFeatureAllowed(tier, pError);
   } catch (...) {
      return true;
   }
}

std::string Gatekeeper::getServerActivationsString() const
{
   std::string retVal = "Server Activations";
   int nodes = core::activation::nodes();
   switch (nodes)
   {
      case 1:
      case 2:
         retVal += " (prod + stage): " + std::to_string(nodes) + " + " + std::to_string(nodes);
         break;
      case INT_MAX:
         retVal += ": unlimited";
         break;
      default:
         return "";
   }

   return retVal;
}

} // namespace gatekeeper
} // namespace server
} // namespace rstudio
