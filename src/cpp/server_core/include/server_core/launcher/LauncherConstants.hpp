/*
 * LauncherConstants.hpp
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

#define kLauncherSocket                         "rserver-launcher.socket"
#define kLauncherSocketPathEnvVar               "RS_LAUNCHER_SOCKET_PATH"
#define kLauncherSharedSecretEnvVar             "RS_LAUNCHER_SHARED_SECRET"
#define kLaunchEndpoint                         "/launch-session"
#define kLauncherStdinMode                      "stdin"
#define kContainerSessionDefaultPort            "8788"
#define kLauncherCreateContainerUser            "create-container-user"
#define kLauncherContainerUserUid               "container-user-uid"
#define kLauncherContainerGroupGid              "container-user-gid"
#define kLauncherContainerUserGroups            "container-user-groups"
#define kLauncherContainerUserHomeDir           "container-user-home-dir"
#define kLauncherContainerUserShell             "container-user-shell"
#define kLauncherForwardEnvironment             "forward-environment"
#define kLauncherProfileRVersion                "RS_PROFILE_R_VERSION"
#define kLauncherRSessionTag                    "rstudio-r-session"
#define kSessionIdTag                           "rstudio-r-session-id"
#define kLauncherRSessionNameTag                "rstudio-r-session-name"
#define kLauncherJupyterSessionTag              "rstudio-jupyter-session"
#define kLauncherVSCodeSessionTag               "rstudio-vscode-session"
#define kLauncherJupyterNotebookTag             "jupyter-notebook"
#define kJupyterPathEnvVar                      "WORKBENCH_JUPYTER_PATH"
#define kJupyterExecEnvVar                      "JUPYTER_EXEC_COMMAND"
#define kVSCodePathEnvVar                       "WORKBENCH_VSCODE_PATH"
#define kVSCodeExecEnvVar                       "VSCODE_EXEC_COMMAND"
#define kVSCodePathDefault                      "/usr/lib/rstudio-server/bin/code-server/bin/code-server"
#define kLauncherEditorExecPath                "exec-path"
