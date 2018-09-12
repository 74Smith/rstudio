/*
 * Options.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <boost/thread.hpp>

#include <core/system/FileMode.hpp>

#include <launcher/ConfigConstants.hpp>
#include <launcher/plugins/Plugin.hpp>

#include <impls/Util.hpp>

#include "Constants.hpp"
#include "Options.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

using namespace rstudio::core;

Options& options()
{
   static Options instance ;
   return instance ;
}

core::ProgramStatus Options::read(int argc, char * const argv[], std::ostream& osWarnings)
{
   using namespace boost::program_options;

   std::string configFile = getConfigFileOption(argc, argv);

   options_description program("program");
   program.add_options()
      (kConfigScratchPath,
       value<std::string>(&scratchPath_)->default_value("/var/lib/rstudio-launcher"),
       "scratch path where miscellaneous data is stored")
      ("job-expiry-hours",
       value<unsigned int>(&jobExpiryHours_)->default_value(24),
       "amount of hours before completed jobs are removed from the system")
      (kConfigServerUser,
       value<std::string>(&serverUser_)->default_value("rstudio-server"),
       "server user to run as")
      (kConfigEnableDebugLogging,
       value<bool>(&enableDebugLogging_)->default_value(false),
       "whether or not to enable verbose debug logging")
      (kConfigThreadPoolSize,
       value<unsigned int>(&threadPoolSize_)->default_value(
          std::max<unsigned int>(4, boost::thread::hardware_concurrency())),
       "total number of threads to use for thread pool")
      (kConfigHeartbeatIntervalSeconds,
       value<unsigned int>(&heartbeatIntervalSeconds_)->default_value(DEFAULT_HEARTBEAT_INTERVAL_SECONDS),
       "heartbeat interval in seconds - 0 to disable")
      ("api-url",
       value<std::string>(&apiUrl_),
       "URL of the Kubernetes API")
      ("auth-token",
       value<std::string>(&authToken_),
       "auth token to use for authenticating with Kubernetes")
      ("pod-watch-timeout-seconds",
       value<unsigned int>(&podWatchTimeoutSeconds_)->default_value(300), // 5 minutes
       "timeout for pod watch endpoint - recommended to have a proactive timeout to prevent hung streams")
      ("profile-config",
       value<std::string>(&profileConfig_)->default_value(kProfilesDefaultFile),
       "path to profile configuration");

   // define program options
   if (configFile.empty())
   {
      FilePath defaultConfigPath("/etc/rstudio/launcher.kubernetes.conf");
      configFile = defaultConfigPath.exists() ? defaultConfigPath.absolutePath() : "";
   }
   program_options::OptionsDescription optionsDesc("rstudio-kubernetes-launcher", configFile);

   // register command line and file sources for config parsing
   optionsDesc.commandLine.add(program);
   optionsDesc.configFile.add(program);

   // read configuration
   ProgramStatus status = program_options::read(optionsDesc, argc, argv, false, true);
   if (status.exit())
      return status;

   if (!scratchPath().exists())
   {
      // ensure scratch path exists
      Error error = scratchPath().ensureDirectory();
      if (error)
      {
         // if the scratch path does not exist, fail out
         osWarnings << "Invalid scratch path - please ensure that it exists" << std::endl;
         return ProgramStatus(true, boost::system::errc::no_such_file_or_directory);
      }

      // set default permissions to rwxr-xr-x to allow everyone to read/traverse
      // but give full access to the server user
      error = core::system::changeFileMode(scratchPath(),
                                           core::system::UserReadWriteExecuteGroupEveryoneReadExecuteMode);
      if (error)
      {
         osWarnings << "Could not set permissions on scratch path - "
                       "it is recommended to set them to rwxr-xr-x" << std::endl;
         return ProgramStatus(true, error.code().value());
      }
   }

   if (profileConfig_ != kProfilesDefaultFile)
   {
      if (!FilePath(profileConfig_).exists())
      {
         osWarnings << "Specified profiles path " << profileConfig_ <<
                       " does not exist. Profiles will not be loaded" << std::endl;
      }
   }

   return status;
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
