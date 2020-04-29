/*
 * ConfigConstants.hpp
 *
 * Copyright (C) 2017-20 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef LAUNCHER_CONFIG_CONSTANTS_HPP
#define LAUNCHER_CONFIG_CONSTANTS_HPP

namespace rstudio {
namespace job_launcher {

#define kConfigOption                   "--"
#define kConfigFile                     "launcher.conf"

#define kConfigAddress                  "address"
#define kConfigPort                     "port"
#define kEnableSsl                      "enable-ssl"
#define kVerifySslCerts                 "verify-ssl-certs"
#define kCertFile                       "certificate-file"
#define kCertKeyFile                    "certificate-key-file"
#define kConfigServerUser               "server-user"
#define kConfigAdminGroup               "admin-group"
#define kConfigAuthEnabled              "authorization-enabled"
#define kConfigThreadPoolSize           "thread-pool-size"
#define kConfigRequestTimeoutSeconds    "request-timeout-seconds"
#define kConfigBootstrapTimeoutSeconds  "bootstrap-timeout-seconds"
#define kConfigEnableDebugLogging       "enable-debug-logging"
#define kConfigUnprivilegedMode         "unprivileged"
#define kConfigScratchPath              "scratch-path"
#define kConfigClusterType              "type"
#define kConfigClusterExe               "exe"
#define kConfigClusterConfigFile        "config-file"
#define kConfigClusterName              "name"
#define kConfigClusterAllowedGroups     "allowed-groups"
#define kConfigHeartbeatIntervalSeconds "heartbeat-interval-seconds"
#define kConfigMaxMessageSize           "max-message-size"
#define kConfigSecureCookieKeyFile      "secure-cookie-key-file"
#define kConfigJobExpiryHours           "job-expiry-hours"
#define kConfigLauncherConfigFile       "launcher-config-file"
#define kConfigPluginName               "plugin-name"

} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_CONFIG_CONSTANTS_HPP
