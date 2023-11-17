/*
 * TierFeatures.hpp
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

#ifndef CORE_TIER_FEATURES_HPP
#define CORE_TIER_FEATURES_HPP

#include <string>

namespace rstudio {
namespace core {
namespace gatekeeper {

#define kTierFeatureAuditRConsole         "audit-rconsole"
#define kTierFeatureAuditRSessions        "audit-rsessions"
#define kTierFeatureDatabricks            "databricks"
#define kTierFeatureDelegatedCredentials  "delegated-credentials"
#define kTierFeatureGraphite              "graphite"
#define kTierFeatureLoadBalancing         "load-balancing"
#define kTierFeatureMonitor               "monitor"
#define kTierFeatureOffHostExecution      "off-host-execution"

enum TierFeature
{
   Auditing_RConsole,
   Auditing_RSessions,
   Databricks,
   DelegatedCredentials,
   Graphite,
   LoadBalancing,
   Monitoring,
   OffHostExecution,

   Unknown
};

TierFeature getTierFeatureForString(const std::string& feature);

namespace errc {

enum errc_t
{
   InvalidLicense = 21
};

const std::string& invalidLicenseCategory();
} // namespace errc

} // namespace gatekeeper
} // namespace core
} // namespace rstudio

#endif // CORE_TIER_FEATURES_HPP
