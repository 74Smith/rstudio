/*
 * HeaderCookieConstantsOverlay.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#ifndef CORE_HTTP_HEADER_CONSTANTS_OVERLAY_HPP
#define CORE_HTTP_HEADER_CONSTANTS_OVERLAY_HPP

// Launcher headers

#define kLauncherSharedSecretHeader "X-RS_Launcher-Secret"

// Server headers

#define kAdminLoginAsUserHeader               "X-RStudio-Admin-LoginAsUser"
#define kAdminSuperuserHeader               "X-RStudio-Admin-Superuser"
#define kAdminUsernameHeader               "X-RStudio-Admin-Username"
#define kBaseAddressCookie "rs-base-address"
#define kRouteCookie "session-host-route"
#define kEventChecksumHeader    "X-RS-Distributed-Event-Checksum"
#define kEventTimestampHeader   "X-RS-Distributed-Event-Timestamp"
#define kMonitorSharedSecretHeader  "X-RS-Monitor-Shared-Secret"
#define kSessionBaseUrlHeader "X-RStudio-Base-Address"
#define kViaHeader             "Via"


#endif // SERVER_CORE_HTTP_HEADER_CONSTANTS_OVERLAY_HPP

