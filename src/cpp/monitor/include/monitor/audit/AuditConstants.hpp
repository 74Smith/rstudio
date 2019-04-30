/*
 * AuditConstants.hpp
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

#ifndef AUDIT_CONSTANTS_HPP
#define AUDIT_CONSTANTS_HPP

#define kAuditDataPath                       "audit-data-path"
#define kAuditDefaultDataPath                "/var/lib/rstudio-server/audit"

#define kAuditRConsoleDir                    "r-console"
#define kAuditRConsole                       "audit-r-console"
#define kAuditRConsoleNone                   "none"
#define kAuditRConsoleInput                  "input"
#define kAuditRConsoleAll                    "all"

#define kAuditRSessionsDir                   "r-sessions"
#define kAuditRSessions                      "audit-r-sessions"
#define kAuditRSessionsFormat                "audit-r-sessions-format"
#define kAuditRSessionsLimitMonths           "audit-r-sessions-limit-months"
#define kAuditRSessionsLimitMb               "audit-r-sessions-limit-mb"
#define kAuditRSessionsLimitMonthsDefault    13
#define kAuditRSessionsLimitMbDefault        1024

#define kAuditRConsoleUserLimitMonths        "audit-r-console-user-limit-months"
#define kAuditRConsoleUserLimitMb            "audit-r-console-user-limit-mb"
#define kAuditRConsoleUserLimitMonthsDefault 0
#define kAuditRConsoleUserLimitMbDefault     50
#define kAuditRConsoleCompress               "audit-r-console-compress"
#define kAuditRConsoleFormat                 "audit-r-console-format"

#define kAuditFormatCsv                      "csv"
#define kAuditFormatJson                     "json"

#endif // AUDIT_CONSTANTS_HPP

