/*
 * Constants.hpp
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

#ifndef MONITOR_HTTP_CONSTANTS_HPP
#define MONITOR_HTTP_CONSTANTS_HPP

#define kMonitorLog                 "/log_message"
#define kMonitorLogMetrics          "/log_metrics"
#define kMonitorLogMultiMetrics     "/log_multi_metrics"
#define kMonitorLogEvent            "/log_event"
#define kMonitorLogConsoleAction    "/log_console_action"
#define kMonitorSharedSecretHeader  "X-RS-Monitor-Shared-Secret"

#define kMonitorLogProgramIdentity  "program-identity"
#define kMonitorLogLevel            "log-level"
#define kMonitorLogMessage          "message"


#endif // MONITOR_HTTP_CONSTANTS_HPP

