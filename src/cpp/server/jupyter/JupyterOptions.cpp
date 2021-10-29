/*
 * JupyterOptions.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#include <server/jupyter/JupyterOptions.hpp>

#include <shared_core/FilePath.hpp>

#include <core/system/Xdg.hpp>

#include "../ServerJobLauncher.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace jupyter {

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
     ("labs-enabled",
      value<bool>(&labsEnabled_)->default_value(false),
      "enables/disables Jupyter Labs integration")
     ("notebooks-enabled",
      value<bool>(&notebooksEnabled_)->default_value(false),
      "enables/disables Jupyter Notebooks integration")
     ("jupyter-exe",
      value<std::string>(&jupyterExe_)->default_value("/usr/local/bin/jupyter"),
      "path to the Jupyter executable")
     ("lab-command",
      value<std::string>(&labCommand_)->default_value("lab"),
      "Jupyter subcommand used to launcher Jupyter Lab server")
     ("lab-version",
      value<std::string>(&labVersion_)->default_value("auto"),
      "the version of JupyterLab in use")
     ("lab-args",
      value<std::string>(&labArgs_)->default_value("--no-browser --allow-root --ip=0.0.0.0"),
      "additional arguments passed to Jupyter lab command")
     ("notebook-command",
      value<std::string>(&notebookCommand_)->default_value("notebook"),
      "Jupyter subcommand used to launch Jupyter Notebook server")
     ("notebook-version",
      value<std::string>(&notebookVersion_)->default_value("auto"),
      "the version of Jupyter Notebook in use")
     ("notebook-args",
      value<std::string>(&notebookArgs_)->default_value("--no-browser --allow-root --ip=0.0.0.0"),
      "additional arguments passed to Jupyter notebook command")
     ("session-clusters",
      value<std::string>(&sessionClusters_)->default_value(""),
      "available clusters for launching Jupyter sessions (or all launcher clusters if empty)")
     ("adhoc-clusters",
      value<std::string>(&adhocClusters_)->default_value(""),
      "available clusters for launching adhoc Jupyter jobs (or all launcher clusters if empty)")
     ("default-session-cluster",
      value<std::string>(&defaultSessionCluster_)->default_value(""),
      "the default launcher cluster to use when launching a Jupyter Session job")
     ("default-session-container-image",
      value<std::string>(&defaultSessionContainerImage_)->default_value(""),
      "the default container image to use when launching a containerized Jupyter Session job")
     ("session-container-images",
      value<std::string>(&sessionContainerImages_)->default_value(""),
      "comma-delimited list of images that may be used for running Jupyter Sessions")
     ("adhoc-container-images",
      value<std::string>(&adhocContainerImages_)->default_value(""),
      "comma-delimited list of images that may be used for launching ad-hoc jobs within Jupyter Sessions")
     ("jupyter-session-path",
      value<std::string>(&jupyterSessionPath_)->default_value("/usr/lib/rstudio-server/bin/jupyter-session-run"),
      "path to jupyter session executable")
     ("session-no-profile",
      value<bool>(&sessionNoProfile_)->default_value(false),
      "whether to disable running of bash profile scripts when starting Jupyter sessions")
     ("session-cull-minutes",
      value<int>(&sessionCullMinutes_)->default_value(120),
      "amount of minutes of idle time before a Jupyter session's kernels and terminals are culled")
     ("session-shutdown-minutes",
      value<int>(&sessionShutdownMinutes_)->default_value(5),
      "amount of minutes of idle time before a Jupyter session is quit after kernels and terminals have been culled")
     ("session-cull-connected",
      value<bool>(&sessionCullConnected_)->default_value(true),
      "whether or not to cull sessions when a browser is connected");

   // define program options
   FilePath defaultConfigPath = core::system::xdg::findSystemConfigFile(
         "Jupyter configuration", "jupyter.conf");
   std::string configFile = defaultConfigPath.exists() ? defaultConfigPath.getAbsolutePath() : "";
   program_options::OptionsDescription optionsDesc("jupyter", configFile);

   optionsDesc.commandLine.add(options);
   optionsDesc.configFile.add(options);

   // read options
   bool help = false;
   const char* const argv[] = {"dummy", nullptr};
   ProgramStatus status = core::program_options::read(optionsDesc,
                                                      1,
                                                      argv,
                                                      &help);

   // forcefully disable Jupyter integration if the Job Launcher is not
   // properly configured (we only support running Jupyter via the Launcher)
   if (!job_launcher::launcherJobsEnabled(job_launcher::JobsEnabledCheck::CHECK_MINIMAL)
       && (labsEnabled_ || notebooksEnabled_))
   {
      LOG_WARNING_MESSAGE("Jupyter sessions may only be used with the Job Launcher. "
                          "Disabling Jupyter integration");
      labsEnabled_ = false;
      notebooksEnabled_ = false;
   }

   // return status
   return status;
}

} // namespace jupyter
} // namespace server
} // namespace rstudio
