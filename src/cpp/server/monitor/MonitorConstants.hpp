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

#ifndef MONITOR_CONSTANTS_HPP
#define MONITOR_CONSTANTS_HPP

// NOTE: these three constants are shared with <server/ServerConstants.hpp>
// (because they are used from within the upstream)
#define kMonitorDefaultSocketPath  "/tmp/rstudio-rserver/rserver-monitor.socket"
#define kMonitorSharedSecretEnvVar     "RS_MONITOR_SHARED_SECRET"
#define kMonitorIntervalSeconds        "monitor-interval-seconds"

#define kMonitorDefaultGraphitePort    2003

#define kMonitorPath                   "monitor-path"
#define kMonitorDomainSocket           "monitor-domain-socket"
#define kMonitorStderrEnabled          "monitor-stderr-enabled"
#define kMonitorRrdEnabled             "monitor-rrd-enabled"
#define kMonitorRrdPath                "monitor-rrd-path"
#define kMonitorRrdArchiveOneMinute    "monitor-rrd-archive-one-minute"
#define kMonitorRrdArchiveFiveMinute   "monitor-rrd-archive-five-minute"
#define kMonitorRrdArchiveHourly       "monitor-rrd-archive-hourly"
#define kMonitorRrdArchiveDaily        "monitor-rrd-archive-daily"
#define kMonitorRrdRrdtoolBinary       "monitor-rrd-rrdtool-binary"
#define kMonitorGraphiteEnabled        "monitor-graphite-enabled"
#define kMonitorGraphiteHost           "monitor-graphite-host"
#define kMonitorGraphitePort           "monitor-graphite-port"

#define kMetricsPath                   "metrics-path"

#define kMonitorRrdStep                60
#define kMonitorRrdHeartbeat           300

#endif // MONITOR_CONSTANTS_HPP

