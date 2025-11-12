/*
 * GateFeatures.cpp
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

#include <core/Log.hpp>
#include <core/gatekeeper/GateFeatures.hpp>

namespace rstudio {
namespace core {
namespace gatekeeper {

Feature getFeatureForString(const std::string& feature)
{
   if (feature == kFeatureAuditRConsole)
      return Auditing_RConsole;
   if (feature == kFeatureAuditRSessions)
      return Auditing_RSessions;
   if (feature == kFeatureDatabricks)
      return Databricks;
   if (feature == kFeatureDelegatedCredentials)
      return DelegatedCredentials;
   if (feature == kFeatureGraphite)
      return Graphite;
   if (feature == kFeatureLoadBalancing)
      return LoadBalancing;
   if (feature == kFeatureMonitor)
      return Monitoring;
   if (feature == kFeatureOffHostExecution)
      return OffHostExecution;
   if (feature == kFeatureAuditedJobs)
      return Audited_Jobs;
   if (feature == kFeatureWorkbenchApi)
      return WorkbenchApi;

   LOG_DEBUG_MESSAGE("Unknown Feature string requested: " + feature);
   return Unknown;
}

namespace errc {

const std::string& invalidLicenseCategory()
{
   static const std::string invalidLicenseCategory = "invalid_license";
   return invalidLicenseCategory;
}

} // namespace errc
} // namespace gatekeeper
} // namespace core
} // namespace rstudio
