/*
 * Options.cpp
 *
 * Copyright (C) 2017-18-18 by RStudio, Inc.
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
namespace local {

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
       "scratch path where logs and job state data are stored")
      ("rsandbox-path",
       value<std::string>(&rsandboxPath_)->default_value(kDefaultSandboxPath),
       "path to rsandbox executable")
      ("job-expiry-hours",
       value<unsigned int>(&jobExpiryHours_)->default_value(24),
       "amount of hours before completed jobs are removed from the system")
      ("save-unspecified-output",
       value<bool>(&saveUnspecifiedOutput_)->default_value(true),
       "whether or not to save output for jobs that don't specify an output path - saved in scratch path")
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
       "number of seconds inbetween a heartbeat - 0 to disable")
      ("unprivileged-mode",
       value<bool>(&unprivilegedMode_)->default_value(false),
       "special unprivileged mode - does not change user, runs without root, no impersonation, single user")
      (kConfigSecureCookieKeyFile,
       value<std::string>(&secureCookieKeyFile_)->default_value(""),
       "secure cookie key file override path");

   // define program options
   if (configFile.empty())
   {
      FilePath defaultConfigPath("/etc/rstudio/launcher.local.conf");
      configFile = defaultConfigPath.exists() ? defaultConfigPath.absolutePath() : "";
   }
   program_options::OptionsDescription optionsDesc("rstudio-local-launcher", configFile);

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
         // if the scratch path does not exist, fail out as it is a critical component
         // of the local launcher implementation
         osWarnings << "Invalid scratch path - please ensure that it exists ";
         return ProgramStatus(true, boost::system::errc::no_such_file_or_directory);
      }

      // set default permissions to rwxr-xr-x to allow everyone to read/traverse
      // but give full access to the server user
      error = core::system::changeFileMode(
               scratchPath(), core::system::UserReadWriteExecuteGroupEveryoneReadExecuteMode);
      if (error)
      {
         osWarnings << "Could not set permissions on scratch path - "
                       "it is recommended to set them to rwxr-xr-x";
         return ProgramStatus(true, error.code().value());
      }
   }

   // ensure rsandbox is installed
   if (!FilePath(rsandboxPath_).exists())
   {
      osWarnings << "Required executable rsandbox not found at: " << rsandboxPath_;
      return ProgramStatus(true, boost::system::errc::no_such_file_or_directory);
   }

   return status;
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
