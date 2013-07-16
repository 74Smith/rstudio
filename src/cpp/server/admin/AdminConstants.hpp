/*
 * AdminConstants.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#ifndef SERVER_ADMIN_CONSTANTS_HPP
#define SERVER_ADMIN_CONSTANTS_HPP


#define kAdminMonitorDataPath      "admin-monitor-data-path"
#define kAdminRrdRrdToolBinary     "admin-rrd-rrdtool-binary"
#define kAdminWwwPath              "admin-www-path"
#define kAdminMetricsPath          "admin-metrics-path"
#define kAdminUpstreamVersion      "admin-upstream-version"
#define kServerAdminSocketPath     "/tmp/rstudio-rserver/rserver-admin.socket"
#define kAdminUsernameHeader       "X-RStudio-Admin-Username"
#define kAdminSuperuserHeader      "X-RStudio-Admin-Superuser"
#define kAdminLoginAsUserHeader    "X-RStudio-Admin-LoginAsUser"
#define kAdminMonitorMinuteArchiveDays "admin-monitor-minute-archive-days"

#endif // SERVER_ADMIN_CONSTANTS_HPP

