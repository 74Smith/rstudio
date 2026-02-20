/*
 * PositronOptions.cpp
 *
 * Copyright (C) 2023 by Posit Software, PBC.
 *
 * Unless you have received this program directly from Posit Software, PBC pursuant
 * to the terms of a commercial license agreement with Posit Software, PBC, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <server/positron/PositronOptions.hpp>

#include <shared_core/FilePath.hpp>

#include <core/system/Xdg.hpp>

#include "../ServerJobLauncher.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace positron {

Options& options()
{
   static Options instance;
   instance.read();
   return instance;
}

ProgramStatus Options::read()
{
   if (initialized_)
      return readStatus_;

   using namespace boost::program_options;

   // verify installation flag
   options_description options("options");
   options.add_options()
     ("enabled",
      value<bool>(&enabled_)->default_value(false),
      "whether positron integration is enabled")
     ("exe",
      value<std::string>(&exe_)->default_value(""),
      "path to the Positron executable")
     ("version",
      value<std::string>(&version_)->default_value("auto"),
      "version of Positron binary")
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
     ("positron-session-path",
      value<std::string>(&positronSessionPath_)->default_value("/usr/lib/rstudio-server/bin/positron-session-run"),
      "path to Positron session executable")
     ("session-no-profile",
      value<bool>(&sessionNoProfile_)->default_value(false),
      "whether to disable running of bash profile scripts when starting Positron sessions")
     ("user-data-dir",
      value<std::string>(&userDataDir_)->default_value("~/.positron-server"),
      "user data directory for Positron sessions")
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
         "Positron configuration", "positron.conf");
   std::string configFile = defaultConfigPath.exists() ? defaultConfigPath.getAbsolutePath() : "";
   program_options::OptionsDescription optionsDesc("positron", configFile);

   optionsDesc.commandLine.add(options);
   optionsDesc.configFile.add(options);

   // Read profile directories
   FilePath profilesDir = core::system::xdg::findSystemConfigDirectory("Positron profiles", "profiles_positron");
   if (profilesDir.exists() && profilesDir.isDirectory())
   {
      std::vector<FilePath> children;
      Error error = profilesDir.getChildren(children);
      if (error)
      {
         LOG_WARNING_MESSAGE("Could not read Positron profiles directory");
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

   // force custom bootstrap directory
   args_ = "--bootstrap-extensions-dir=/usr/lib/rstudio-server/bin/positron-server/extensions/custom-bootstrap " + args_;

   // forcefully disable positron integration if the Job Launcher is not
   // properly configured (we only support running additional workbenches via the Launcher)
   if (!job_launcher::launcherJobsEnabled(job_launcher::JobsEnabledCheck::CHECK_MINIMAL)
       && enabled_)
   {
      LOG_WARNING_MESSAGE("Positron sessions may only be used with the Job Launcher. "
                          "Disabling Positron integration");
      enabled_ = false;
   }

   initialized_ = true;
   readStatus_ = status;
   return readStatus_;
}



} // namespace positron
} // namespace server
} // namespace rstudio
