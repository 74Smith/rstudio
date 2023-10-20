/*
 * MonitorConstants.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#ifndef SERVER_MONITOR_CONSTANTS_HPP
#define SERVER_MONITOR_CONSTANTS_HPP

#define kMonitorDefaultGraphitePort    2003

#define kMonitorPath                   "monitor-path"
#define kMonitorDomainSocket           "monitor-domain-socket"
#define kMonitorDataPath               "monitor-data-path"
#define kMonitorCreateDataDirs         "monitor-create-data-dirs"
#define kMonitorRStudioSessionMetrics  "monitor-rstudio-session-metrics"
#define kMonitorStderrEnabled          "monitor-stderr-enabled"
#define kMonitorRrdEnabled             "monitor-rrd-enabled"
#define kMonitorRrdRrdtoolBinary       "monitor-rrd-rrdtool-binary"
#define kMonitorGraphiteEnabled        "monitor-graphite-enabled"
#define kMonitorGraphiteHost           "monitor-graphite-host"
#define kMonitorGraphitePort           "monitor-graphite-port"
#define kMonitorGraphiteClientId       "monitor-graphite-client-id"

#define kMonitorOptionEnabled          "1"
#define kMonitorOptionDisabled         "0"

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

