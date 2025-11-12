/*
 * WorkspacesOptions.cpp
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

#include "WorkspacesOptions.hpp"

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/SocketRpc.hpp>

#include <core/system/Environment.hpp>
#include <core/system/System.hpp>
#include <core/system/Xdg.hpp>

#include <core/r_util/RUserData.hpp>

#include <monitor/MonitorConstants.hpp>

#include <session/SessionConstants.hpp>

#include "workspaces-config.h"

using namespace rstudio::core;

namespace {

FilePath getPwbDataDir(const FilePath& homePath)
{
   std::string dataDir = system::getenv("XDG_DATA_DIR");
   if (!dataDir.empty())
      return FilePath(dataDir).completeChildPath("pwb");

   return FilePath(homePath).completeChildPath(".local/share/pwb");
}

}

namespace rstudio {
namespace session {
namespace workspaces {

Options& options()
{
   static Options instance;
   return instance;
}
   
ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options;
   
   // establish program identity
   programIdentity_ = "rworkspaces-" + core::system::username();


   // get the shared secret
   monitorSharedSecret_ = core::system::getenv(kMonitorSharedSecretEnvVar);
   core::system::unsetenv(kMonitorSharedSecretEnvVar);

   // get socket rpc shared secret
   // used to verify authenticity of the RPC request
   // when sending RPC to launcher sessions
   //
   // note: env var is unset when loaded by socket_rpc
   rpcSharedSecret_ = core::system::getenv(kServerRpcSecretEnvVar);

   // get the client ipc uid
   limitRpcClientUid_ = -1;
   std::string limitUid = core::system::getenv(kRStudioLimitRpcClientUid);
   if (!limitUid.empty())
   {
      limitRpcClientUid_ = core::safe_convert::stringTo<int>(limitUid, -1);
      core::system::unsetenv(kRStudioLimitRpcClientUid);
   }

   // get the names of the user directories
   userHomePath_ = core::system::userHomePath("R_USER|HOME");
   // rstudio scratch path (~/.local/share/rstudio)
   userScratchPath_ = core::system::xdg::userDataDir();
   // pwb xdg dir: ~/.local/share/pwb
   pwbUserDataDir_ = getPwbDataDir(userHomePath_);

   // migrate data from the old state folder if necessary
   Error error = core::r_util::migrateUserStateIfNecessary(r_util::SessionTypeServer);
   if (error)
     LOG_ERROR(error);

   std::string vscodeUserDataDir;
   std::string positronUserDataDir;
   options_description workspaces("workspaces");
   workspaces.add_options()
         ("server-shared-storage-path",
          value<std::string>(&sharedStoragePath_)->default_value(""),
          "path to shared storage directory")
         ("session-limit",
          value<int>(&sessionLimit_)->default_value(0),
          "the maximum allowed number of sessions")
         ("workspaces-www-path",
          value<std::string>(&wwwPath_)->default_value("www-workspaces"),
          "path for workspaces www files")
         ("www-frame-origin", 
          value<std::string>(&wwwFrameOrigin_)->default_value("none"),
          "allowed origin for hosting frame")
         ("server-project-sharing",
          value<std::string>(&allowProjectSharing_)->default_value("1"),
          "allow project sharing")
         ("launcher-sessions-enabled",
          value<std::string>(&launcherSessionsEnabled_)->default_value("0"),
          "whether or not launcher sessions are being used")
         ("launcher-jobs-enabled",
          value<std::string>(&launcherJobsEnabled_)->default_value("0"),
          "whether or not launcher ad-hoc jobs are enabled")
         ("jupyter-labs-enabled",
          value<std::string>(&jupyterLabsEnabled_)->default_value("0"),
          "whether or not jupyter labs jobs are enabled")
         ("jupyter-notebooks-enabled",
          value<std::string>(&jupyterNotebooksEnabled_)->default_value("0"),
          "whether or not jupyter notebook jobs are enabled")
         ("vscode-enabled",
          value<std::string>(&vscodeEnabled_)->default_value("0"),
          "whether or not vscode sessions are enabled")
         ("positron-enabled",
          value<std::string>(&positronEnabled_)->default_value("0"),
          "whether or not positron sessions are enabled")
         ("code-server-user-data-dir",
          value<std::string>(&vscodeUserDataDir)->default_value("~/.vscode-server"),
          "path to code-server user data directory")
         ("positron-user-data-dir",
          value<std::string>(&positronUserDataDir)->default_value("~/.positron-server"),
          "path to Positron user data directory")
         ("vscode-profile-dir",
          value<std::string>(&vscodeProfileDir_)->default_value(""),
          "path to vscode profile directory")
         ("positron-profile-dir",
          value<std::string>(&positronProfileDir_)->default_value(""),
          "path to Positron profile directory")
         ("clear-vscode-db-on-logout",
          value<std::string>(&clearVSCodeDbOnLogout_)->default_value("1"),
          "whether to clear the user's browser state on logout")
         ("clear-positron-db-on-logout",
          value<std::string>(&clearPositronDbOnLogout_)->default_value("1"),
          "whether to clear the user's browser state on logout")
         ("session-use-file-storage",
          value<std::string>(&sessionUseFileStorage_)->default_value("1"),
          "whether to use file system storage for sessions, or database storage")
         ("rstudio-pro-enabled",
          value<std::string>(&rstudioProEnabled_)->default_value("1"),
          "whether or not rstudio pro sessions are enabled")
         ("vscode-session-timeout-kill-hours",
          value<double>(&vscodeSessionTimeoutKillHours_)->default_value(0),
          "time, in hours, to allow a vscode session to be idle before terminating it")
         ("positron-session-timeout-kill-hours",
          value<double>(&positronSessionTimeoutKillHours_)->default_value(0),
          "time, in hours, to allow a positron session to be idle before terminating it")
         ("user-limit-status",
          value<std::string>(&userLimitStatus_)->default_value("-1"),
          "status of the user limit: -1 (under), 0 (at), 1 (over)");

   // read any session options that need to be available in workspaces
   options_description session("session");
   session.add_options()
      ("session-first-project-template-path",
       value<std::string>(&firstProjectTemplatePath_)->default_value(""),
       "first project template path");

   // define program options
   program_options::OptionsDescription optionsDesc("rworkspaces");
   optionsDesc.commandLine.add(workspaces);

   // session options that are needed by workspaces
   FilePath defaultConfigPath(
             core::system::xdg::systemConfigFile("rsession.conf"));
   std::string configFile = defaultConfigPath.exists() ?
                                 defaultConfigPath.getAbsolutePath() : "";

   program_options::OptionsDescription sessionDesc("rworkspaces",
                                                   configFile);
   sessionDesc.configFile.add(session);

   // read options (allow unrecognized since this will be getting
   // the session command line)
   std::vector<std::string> unrecognized;
   ProgramStatus status = core::program_options::read(optionsDesc,
                                                      argc,
                                                      argv,
                                                      &unrecognized);
   if (status.exit())
      return status;

   // read session options
   // if these fail, just continue without warning
   // we do this because session options are not critical
   // for workspaces to function properly
   status = core::program_options::read(sessionDesc,
                                        1, //simulate there being no arguments (only program name is passed)
                                        argv,
                                        &unrecognized,
                                        true); // allow parsing of unrecognized options within the config file

   if (status.exit())
      LOG_WARNING_MESSAGE("Could not parse rsession.conf file. Some workspaces parameters may be initialized to default values.");

   // get options from environment variables
   showUserHomePage_ = core::system::getenv(kRStudioUserHomePage) == "1";
   core::system::unsetenv(kRStudioUserHomePage);

   useLegacyHomepage_ = core::system::getenv("RSTUDIO_USE_LEGACY_HOMEPAGE") == "1";
   core::system::unsetenv("RSTUDIO_USE_LEGACY_HOMEPAGE");

   // expand $USER if present in path
   core::system::Options environment;
   core::system::setenv(&environment, "USER", core::system::username());
   core::system::setenv(&environment, "HOME", userHomePath_.getAbsolutePath());
   std::string vscodeUserDataDirExpanded = core::system::expandEnvVars(environment, vscodeUserDataDir);

   vscodeUserDataDir_ = FilePath::resolveAliasedPath(vscodeUserDataDirExpanded, userHomePath_);
   positronUserDataDir_ = FilePath::resolveAliasedPath(positronUserDataDir, userHomePath_);

   // return status
   return ProgramStatus::run();
}

std::int64_t Options::timeout() const
{
   return 5 * 60 * 1000000; // 5 minutes in microseconds
}


} // namespace workspaces
} // namespace session
} // namespace rstudio
