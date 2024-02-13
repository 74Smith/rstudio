/*
 * LauncherOptions.cpp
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


#include "LauncherOptions.hpp"

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>
#include <core/system/Environment.hpp>
#include <core/r_util/RVersionsPosix.hpp>

#include <monitor/MonitorConstants.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include <server_core/launcher/LauncherConstants.hpp>

#include <session/SessionOptionsOverlay.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace launcher {

Options& options()
{
   static Options instance;
   return instance;
}
   
ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options;
   
   // put the shared secrets into a secure dictionary 
   secrets_.allocate();
   secrets_.set(kMonitorSharedSecretEnvVar,
                core::system::getenv(kMonitorSharedSecretEnvVar));
   core::system::unsetenv(kMonitorSharedSecretEnvVar);
   secrets_.set(kLauncherSharedSecretEnvVar,
                core::system::getenv(kLauncherSharedSecretEnvVar));
   core::system::unsetenv(kLauncherSharedSecretEnvVar);

   // launcher options
   options_description launcher("launcher");
   launcher.add_options()
      ("server-user",
       value<std::string>(&serverUser_),
       "user to run server as")
      ("pam-profile",
       value<std::string>(&pamProfile_)->default_value(""),
       "pam profile to use for sessions")
      ("pam-sessions-close",
       value<bool>(&pamSessionsClose_)->default_value(true),
       "close PAM session when R session exits")
      ("pam-sessions-enabled",
       value<bool>(&pamSessionsEnabled_)->default_value(true),
       "whether or not to use PAM sessions")
      ("pam-sessions-require-password-prompt",
       value<bool>(&pamSessionsRequirePasswordPrompt_)->default_value(true),
       "whether or not to require the default Password: prompt for sending password")
      (kSharedStoragePath,
       value<std::string>(&sharedStoragePath_)->default_value(""))
      (kServerProjectSharing,
       value<bool>(&projectSharingEnabled_),
       "allow project sharing")
      (kLauncherStdinMode,
       bool_switch(&stdinMode_)->default_value(false),
       "read from stdin instead of socket")
      ("log-stderr",
       bool_switch(&logStderr_),
       "log to stderr in addition to syslog")
      (kLauncherCreateContainerUser,
       value<bool>(&createContainerUser_)->default_value(false),
       "whether or not to create a user entry for the launching user")
      (kLauncherContainerUserUid,
       value<std::string>(&containerUserUid_)->default_value(""),
       "user id of the user to create")
      (kLauncherContainerGroupGid,
       value<std::string>(&containerUserGid_)->default_value(""),
       "group id of the user to create")
      (kLauncherContainerUserGroups,
       value<std::string>(&containerUserGroups_)->default_value(""),
       "comma separated list of groups to create and add to the user - e.g. groupName1=123,groupName2=345")
      (kLauncherContainerUserHomeDir,
       value<std::string>(&containerUserHomeDir_)->default_value(""),
       "home directory of the user to create")
      (kLauncherContainerUserShell,
       value<std::string>(&containerUserShell_)->default_value(""))
      (kLauncherForwardEnvironment,
       value<bool>(&forwardEnvironment_)->default_value(false),
       "whether or not to forward environment variables when launching the session")
      (kRServerAddress,
       value<std::string>(&serverAddress_)->default_value(""),
       "Specifies the rserver address to connect to for RPCs (used in Launcher mode).")
      (kRServerTcpPort,
       value<std::string>(&serverPort_)->default_value(""),
       "Specifies the rserver port to connect to for RPCs (used in Launcher mode).")
      (kRServerVerifySslCerts,
       value<bool>(&verifySslCerts_)->default_value(true),
       "Indicates whether or not to enforce SSL certificate verification for connections to rserver.")
      (kRServerConnectionTimeout,
       value<int>(&connectionTimeout_)->default_value(10),
       "Specifies the connection timeout for RPCs (used in Launcher mode).")
      ("session-use-file-storage",
       value<bool>(&sessionUseFileStorage_)->default_value(true),
       "Specifies the type of storage to use for session metadata.")
      (kLauncherEditorExecPath,
       value<std::string>(&editorExecPath_)->default_value(""),
       "Specifies the path configured to use for the editor executable.")
      ("aws-role-arn",
       value<std::string>(&awsRoleArn_)->default_value(""),
       "The AWS role ARN to assume for the session, if any.")
      ("aws-role-session-name",
       value<std::string>(&awsRoleSessionName_)->default_value(""),
       "The AWS role session name to assume for the session, if any.")
      ("databricks-instance",
       value<std::string>(&databricksInstance_)->default_value(""),
       "The Databricks Workspace URL to use for the session, if any.")
      ("snowflake-account",
       value<std::string>(&snowflakeAccount_)->default_value(""),
       "The Snowflake account ID to use for the session, if any.")
      ("snowflake-role",
       value<std::string>(&snowflakeRole_)->default_value(""),
       "The Snowflake role to use for the session, if any.")
      ("runtime-dir",
       value<std::string>(&runtimeDir_)->default_value(""),
       "A path to a runtime directory for session data.");

   // define program options (allow positional specification)
   program_options::OptionsDescription optionsDesc("rserver-launcher");
   optionsDesc.commandLine.add(launcher);

   // read options
   ProgramStatus status = core::program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;
   
   // get R versions path
   rVersionsPath_ = FilePath(core::system::getenv(kRStudioRVersionsPath));
   core::system::unsetenv(kRStudioRVersionsPath);

   // return status
   return ProgramStatus::run();
}

} // namespace launcher
} // namespace rstudio
