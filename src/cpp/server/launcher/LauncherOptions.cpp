/*
 * LauncherOptions.cpp
 *
 * Copyright (C) 2009-16 by RStudio, Inc.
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
#include <server/launcher/LauncherConstants.hpp>

#include <session/SessionOptionsOverlay.hpp>

using namespace rstudio::core ;

namespace rstudio {
namespace launcher {

Options& options()
{
   static Options instance ;
   return instance ;
}
   
ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options ;
   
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
      (kSharedStoragePath,
       value<std::string>(&sharedStoragePath_)->default_value(""))
      (kServerProjectSharing,
       value<bool>(&projectSharingEnabled_),
       "allow project sharing")
      (kLauncherStdinMode,
       bool_switch(&stdinMode_)->default_value(false),
       "read from stdin instead of socket")
      (kRServerAddress,
       value<std::string>(&rserverAddress_)->default_value(""),
       "rserver callback address")
      (kRServerTcpPort,
       value<std::string>(&rserverPort_)->default_value(""),
       "rserver callback port")
      (kWwwPortSessionOption,
       value<std::string>(&rsessionPort_)->default_value("0"),
       "rsession TCP/IP listen port")
      ("log-stderr",
       bool_switch(&logStderr_),
       "log to stderr in addition to syslog")
      (kLauncherCreateContainerUser,
       value<bool>(&createContainerUser_)->default_value("0"),
       "whether or not to create a user entry for the launching user")
      (kLauncherContainerUserUid,
       value<std::string>(&containerUserUid_)->default_value(""),
       "user id of the user to create")
      (kLauncherContainerGroupGid,
       value<std::string>(&containerUserGid_)->default_value(""),
       "group id of the user to create");
   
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
