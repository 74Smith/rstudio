/*
 * HeaderCookieConstants.hpp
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

#ifndef CORE_HTTP_HEADER_CONSTANTS_HPP
#define CORE_HTTP_HEADER_CONSTANTS_HPP

// Core constanats
//// Core cookies

#define kCSRFTokenCookie              "rs-csrf-token"
#define kLegacyCookieSuffix           "-legacy"
#define kPortTokenCookie              "port-token"
#define kUserIdCookie                 "user-id"
#define kUserListCookie               "user-list-id"
#define kPersistAuthCookie            "persist-auth"

//// Core headers
#define kCSRFTokenHeader              "X-RS-CSRF-Token"
#define kRStudioRpcCookieHeader       "X-RS-Session-Server-RPC-Cookie"
#define kServerRpcSecretHeader        "X-RS-Session-Server-RPC-Secret"
#define kVirtualPathHeader            "X-RStudio-Virtual-Path"

// NOTE: Remove block when Ghost Orchid 2021.09 is not supported ===================================
#define kOldCSRFTokenCookie           "csrf-token"
#define kOldCSRFTokenHeader           "X-CSRF-Token"
// =================================================================================================

// Desktop constants
#define kPostbackExitCodeHeader       "X-Postback-ExitCode"

// Session constants
//#define kPostbackExitCodeHeader       "X-Postback-ExitCode"

// Server constants
#define kRStudioRpcRefreshAuthCreds   "X-RStudio-Refresh-Auth-Creds"
#define kRStudioSessionRequiredHeader "X-RStudio-Session-Required"
#define kSessionOriginalUri           "X-RStudio-Session-Original-Uri"

#endif // SERVER_CORE_HTTP_HEADER_CONSTANTS_HPP

