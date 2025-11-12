/*
 * GateFeatures.hpp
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

#ifndef GATE_FEATURES_HPP
#define GATE_FEATURES_HPP

#include <string>

namespace rstudio {
namespace core {
namespace gatekeeper {

#define kFeatureAuditRConsole         "audit-rconsole"
#define kFeatureAuditRSessions        "audit-rsessions"
#define kFeatureDatabricks            "databricks"
#define kFeatureDelegatedCredentials  "delegated-credentials"
#define kFeatureGraphite              "graphite"
#define kFeatureLoadBalancing         "load-balancing"
#define kFeatureMonitor               "monitor"
#define kFeatureOffHostExecution      "off-host-execution"
#define kFeatureAuditedJobs           "audited-jobs"
#define kFeatureWorkbenchApi          "workbench-api"

enum Feature
{
   Audited_Jobs,
   Auditing_RConsole,
   Auditing_RSessions,
   Databricks,
   DelegatedCredentials,
   Graphite,
   LoadBalancing,
   Monitoring,
   OffHostExecution,
   WorkbenchApi,

   Unknown
};

Feature getFeatureForString(const std::string& feature);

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

#endif // GATE_FEATURES_HPP
