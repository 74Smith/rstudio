/*
 * VSCodeOptions.cpp
 *
 * Copyright (C) 2022 by RStudio, Inc.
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

#include <server/vscode/VSCodeOptions.hpp>

#include <shared_core/FilePath.hpp>

#include <core/system/Xdg.hpp>

#include "../ServerJobLauncher.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace vscode {

Options& options()
{
   static Options instance;
   return instance;
}

ProgramStatus Options::read()
{
   using namespace boost::program_options;

   // verify installation flag
   options_description options("options");
   options.add_options()
     ("enabled",
      value<bool>(&enabled_)->default_value(false),
      "whether vscode integration is enabled")
     ("exe",
      value<std::string>(&exe_)->default_value(""),
      "path to the code server executable")
     ("version",
      value<std::string>(&version_)->default_value("auto"),
      "version of code server binary")
     ("min-ext-version",
      value<std::string>(&minExtVersion_)->default_value("auto"),
      "deprecated: Workbench installation now includes the extension")
     ("args",
      value<std::string>(&args_)->default_value("--host=0.0.0.0"),
      "additional arguments passed to executable")
     ("session-clusters",
      value<std::string>(&sessionClusters_)->default_value(""),
      "available clusters for launching sessions (or all launcher clusters if empty)")
     ("default-session-cluster",
      value<std::string>(&defaultSessionCluster_)->default_value(""),
      "the default launcher cluster to use when launching a session job")
     ("default-session-container-image",
      value<std::string>(&defaultSessionContainerImage_)->default_value(""),
      "the default container image to use when launching a containerized session job")
     ("session-container-images",
      value<std::string>(&sessionContainerImages_)->default_value(""),
      "comma-delimited list of images that may be used for running sessions")
     ("vscode-session-path",
      value<std::string>(&vscodeSessionPath_)->default_value("/usr/lib/rstudio-server/bin/vscode-session-run"),
      "path to vscode session executable")
     ("session-no-profile",
      value<bool>(&sessionNoProfile_)->default_value(false),
      "whether to disable running of bash profile scripts when starting vscode sessions")
     ("user-data-dir",
      value<std::string>(&userDataDir_)->default_value(""),
      "path to the code-server user data directory")
     ("allow-file-downloads",
      value<bool>(&allowFileDownloads_)->default_value(true),
      "whether downloading files or saving files from a vscode session to a local machine is enabled")
     ("allow-file-uploads",
      value<bool>(&allowFileUploads_)->default_value(true),
      "whether uploading files from a local machine into a vscode session is enabled")
     ("clear-browser-state",
      value<bool>(&clearBrowserState_)->default_value(true),
      "whether to clear the user's browser state on logout")
     ("session-timeout-kill-hours",
      value<double>(&sessionTimeoutKillHours_)->default_value(0),
      "amount of time, in hours (decimal values are allowed), to allow a session to be idle before termination");

   // define program options
   FilePath defaultConfigPath = core::system::xdg::findSystemConfigFile(
         "VS Code configuration", "vscode.conf");
   std::string configFile = defaultConfigPath.exists() ? defaultConfigPath.getAbsolutePath() : "";
   program_options::OptionsDescription optionsDesc("vscode", configFile);

   optionsDesc.commandLine.add(options);
   optionsDesc.configFile.add(options);

   // Read profile directories
   FilePath profilesDir = core::system::xdg::findSystemConfigDirectory("VS Code profiles", "profiles_vscode");
   if (profilesDir.exists() && profilesDir.isDirectory())
   {
      std::vector<FilePath> children;
      Error error = profilesDir.getChildren(children);
      if (error)
      {
         LOG_WARNING_MESSAGE("Could not read VS Code profiles directory");
         LOG_ERROR(error);
      }
      else
      {
         for (const auto& child : children)
         {
            if (child.isDirectory())
               profileDirs_.push_back(child);
         }
      }
   }

   // read options
   bool help = false;
   const char* const argv[] = {"dummy", nullptr};
   ProgramStatus status = core::program_options::read(optionsDesc,
                                                      1,
                                                      argv,
                                                      &help);

   // forcefully disable vscode integration if the Job Launcher is not
   // properly configured (we only support running additional workbenches via the Launcher)
   if (!job_launcher::launcherJobsEnabled(job_launcher::JobsEnabledCheck::CHECK_MINIMAL)
       && enabled_)
   {
      LOG_WARNING_MESSAGE("VSCode sessions may only be used with the Job Launcher. "
                          "Disabling VSCode integration");
      enabled_ = false;
   }

   // return status
   return status;
}

} // namespace vscode
} // namespace server
} // namespace rstudio
