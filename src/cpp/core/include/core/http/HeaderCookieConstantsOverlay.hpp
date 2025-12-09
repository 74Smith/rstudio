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

#include <core/http/HeaderCookieConstants.hpp>

// NOTE: All cookie and header constants should be defined in this file. When making changes to this
// file, keep cookies and headers grouped together and alphabetized within each section. Be sure to
// document all changes in the Header and Cookie Dictionary at
// docs/server/access_and_security/header_cookie_dictionary.qmd

// Cookie Constants ================================================================================
constexpr const char* kBaseAddressCookie = "rs-base-address";
constexpr const char* kLauncherSharedSecretHeader = "X-RS_Launcher-Secret";
constexpr const char* kRouteCookie = "session-host-route";

// Header Constants ================================================================================
constexpr const char* kAdminLoginAsUserHeader = "X-RStudio-Admin-LoginAsUser";
constexpr const char* kAdminSuperuserHeader = "X-RStudio-Admin-Superuser";
constexpr const char* kAdminUsernameHeader = "X-RStudio-Admin-Username";
constexpr const char* kEventChecksumHeader = "X-RS-Distributed-Event-Checksum";
constexpr const char* kEventTimestampHeader = "X-RS-Distributed-Event-Timestamp";
constexpr const char* kMonitorSharedSecretHeader = "X-RS-Monitor-Shared-Secret";
constexpr const char* kSessionBaseUrlHeader = "X-RStudio-Base-Address";
constexpr const char* kViaHeader = "Via";
constexpr const char* kViaHeaderValue = "1.1 RStudio";

#endif // SERVER_CORE_HTTP_HEADER_CONSTANTS_OVERLAY_HPP
