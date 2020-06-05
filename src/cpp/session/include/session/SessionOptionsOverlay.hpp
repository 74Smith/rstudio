/*
 * SessionOptionsOverlay.hpp
 *
 * Copyright (C) 2020 by RStudio, PBC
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

#ifndef SESSION_OPTIONS_OVERLAY_HPP
#define SESSION_OPTIONS_OVERLAY_HPP

#include <session/SessionOptions.hpp>

#define kFilebasePath                        "filebase-path"
#define kSharedStoragePath                   "server-shared-storage-path"
#define kTutorialApiEnabled                  "tutorial-api-enabled"
#define kTutorialApiParentNotifyEnabled      "tutorial-api-parent-notify-enabled"
#define kTutorialApiClientOrigin             "tutorial-api-client-origin"
#define kNfs4Domain                          "nfs4-domain"
#define kTimeoutSessionKillOption            "session-timeout-kill-hours"
#define kRServerAddress                      "rserver-address"
#define kRServerTcpPort                      "rserver-tcp-port"
#define kRServerVerifySslCerts               "rserver-verify-ssl-certs"
#define kCloudFolderEnabled                  "cloud-folder-enabled"
#define kRStudioRVersionsJson                "RS_R_VERSIONS_JSON"
#define kRVersionsJson                       "r-versions-json"
#define kSessionProxyEnabled                 "session-proxy-enabled"
#define kSessionProxyPort                    "session-proxy-port"
#define kLauncherAvailable                   "launcher-available"
#define kSessionCollabServer                 "session-collab-server"
#endif // SESSION_OPTIONS_OVERLAY_HPP

