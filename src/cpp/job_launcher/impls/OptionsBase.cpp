/*
* OptionsBase.cpp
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

#include <impls/OptionsBase.hpp>

#include <boost/thread.hpp>

#include <shared_core/FilePath.hpp>
#include <core/ProgramOptions.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/FileUtils.hpp>

#include <launcher/ConfigConstants.hpp>
#include <launcher/plugins/PluginHeartbeatTimer.hpp>

#include <impls/Util.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {
namespace impls {

core::ProgramStatus OptionsBase::read(
   int argc,
   char * const argv[],
   std::ostream& osWarnings)
{
   using namespace boost::program_options;

   options_description program("program");
   program.add_options()
      (kConfigPluginName,
       value<std::string>(&pluginName_)->default_value(""),
       "name of this plugin")
      (kConfigScratchPath,
       value<std::string>(&scratchPath_)->default_value("/var/lib/rstudio-launcher"),
       "scratch path where job state and plugin data are stored")
      (kConfigLoggingDir,
       value<std::string>(&loggingDir_)->default_value("/var/log/rstudio/launcher"),
       "directory where debug logs should be written")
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
      (kConfigLauncherConfigFile,
       value<std::string>(&launcherConfigFile_)->default_value(""),
       "path to launcher config file");

   std::string configFile = getConfigFileOption(argc, argv);
   // define program options
   if (configFile.empty())
   {
      FilePath defaultConfigPath(defaultConfigFile_);
      configFile = defaultConfigPath.exists() ? defaultConfigPath.getAbsolutePath() : "";
   }

   return readImpl(argc, argv, configFile, osWarnings, program);
}

} // namspace impls
} // namespace job_launcher
} // namespace rstudio
