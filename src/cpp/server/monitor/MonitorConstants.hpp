/*
 * MonitorConstants.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#ifndef SERVER_MONITOR_CONSTANTS_HPP
#define SERVER_MONITOR_CONSTANTS_HPP

#define kMonitorDefaultGraphitePort    2003

#define kMonitorPath                   "monitor-path"
#define kMonitorDomainSocket           "monitor-domain-socket"
#define kMonitorDataPath               "monitor-data-path"
#define kMonitorStderrEnabled          "monitor-stderr-enabled"
#define kMonitorRrdEnabled             "monitor-rrd-enabled"
#define kMonitorRrdRrdtoolBinary       "monitor-rrd-rrdtool-binary"
#define kMonitorGraphiteEnabled        "monitor-graphite-enabled"
#define kMonitorGraphiteHost           "monitor-graphite-host"
#define kMonitorGraphitePort           "monitor-graphite-port"

#define kMetricsPath                   "metrics-path"

#define kMonitorRrdStep                60
#define kMonitorRrdHeartbeat           300
#define kMonitorRrdArchiveOneMinute    43200  // 30 days
#define kMonitorRrdArchiveFiveMinute   25920  // 90 days
#define kMonitorRrdArchiveHourly       8760   // 1 year
#define kMonitorRrdArchiveDaily        1825   // 5 years

#ifdef __APPLE__
#define kMonitorDefaultRrdBinaryPath   "/opt/local/bin/rrdtool"
#else
#define kMonitorDefaultRrdBinaryPath   "/usr/bin/rrdtool"
#endif

#define kMonitorDefaultDataPath        "/var/lib/rstudio-server/monitor"


#endif // SERVER_MONITOR_CONSTANTS_HPP

