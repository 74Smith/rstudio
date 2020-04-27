/*
 * AdminConstants.hpp
 *
 * Copyright (C) 2009-16 by RStudio, PBC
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

#ifndef SERVER_ADMIN_CONSTANTS_HPP
#define SERVER_ADMIN_CONSTANTS_HPP


#define kAdminMonitorDataPath              "admin-monitor-data-path"
#define kAdminRrdRrdToolBinary             "admin-rrd-rrdtool-binary"
#define kAdminWwwPath                      "admin-www-path"
#define kAdminWwwIFrameEmbedding           "www-iframe-embedding"
#define kAdminLegacyCookies                "www-legacy-cookies"
#define kAdminWwwFrameOrigin               "www-frame-origin"
#define kAdminUpstreamVersion              "admin-upstream-version"
#define kServerAdminSocket                 "rserver-admin.socket"
#define kServerAdminSocketPathEnvVar       "RS_SERVER_ADMIN_SOCKET_PATH"
#define kAdminUsernameHeader               "X-RStudio-Admin-Username"
#define kAdminSuperuserHeader              "X-RStudio-Admin-Superuser"
#define kAdminLoginAsUserHeader            "X-RStudio-Admin-LoginAsUser"
#define kAdminMonitorMinuteArchiveDays     "admin-monitor-minute-archive-days"
#define kAdminMonitorLogUseServerTimeZone  "admin-monitor-log-use-server-time-zone"

#endif // SERVER_ADMIN_CONSTANTS_HPP

