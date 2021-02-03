/*
 * Options.cpp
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

#include "Options.hpp"

#include <boost/thread.hpp>

#include <core/ProgramOptions.hpp>

#include <core/system/Xdg.hpp>

#include <launcher/ConfigConstants.hpp>
#include <launcher/LauncherConfig.hpp>
#include <launcher/plugins/Plugin.hpp>

#include <impls/Constants.hpp>
#include <impls/Util.hpp>

#define kLauncherLocalConf "launcher.local.conf"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

using namespace rstudio::core;

Options& options()
{
   static Options instance;
   return instance;
}

Options::Options():
    OptionsBase(core::system::xdg::systemConfigFile(kLauncherLocalConf).getAbsolutePath())
{

}

core::ProgramStatus Options::readImpl(
   int argc,
   char * const argv[],
   const std::string& configFile,
   std::ostream& osWarnings,
   boost::program_options::options_description& program)
{
   using namespace boost::program_options;

   program.add_options()
      ("rsandbox-path",
       value<std::string>(&rsandboxPath_)->default_value(kDefaultSandboxPath),
       "path to rsandbox executable")
      ("save-unspecified-output",
       value<bool>(&saveUnspecifiedOutput_)->default_value(true),
       "whether or not to save output for jobs that don't specify an output path - saved in scratch path")
      ("unprivileged",
       value<bool>(&unprivileged_)->default_value(false),
       "unprivileged mode - may not change user, may attempt to run without root, no root required for child processes")
      ("unprivileged-mode",
       value<bool>(&unprivilegedMode_)->default_value(false),
       "(Deprecated: use 'unprivileged' instead) unprivileged mode - may not change user, may attempt to run without root, no root required for child processes")
      (kConfigSecureCookieKeyFile,
       value<std::string>(&secureCookieKeyFile_)->default_value(""),
       "secure cookie key file override path")
      ("node-connection-timeout-seconds",
       value<int>(&nodeConnectionTimeoutSeconds_)->default_value(3),
       "amount of seconds to allow for outgoing connections to other nodes in a load balanced cluster "
       "or 0 to use the system default")
      ("verify-ssl-certs",
       value<bool>(&verifySslCerts_)->default_value(true),
       "whether or not to enforce validation of ssl certificates when connecting to the api-url")
      ("stream-idle-timeout-seconds",
       value<int>(&streamIdleTimeoutSeconds_)->default_value(300),
       "amount of seconds of idle time allowed for streams before they are reconnected");

   program_options::OptionsDescription optionsDesc("rstudio-local-launcher", configFile);

   // register command line and file sources for config parsing
   optionsDesc.commandLine.add(program);
   optionsDesc.configFile.add(program);

   // read configuration
   ProgramStatus status = program_options::read(optionsDesc, argc, argv, false, true);
   if (status.exit())
      return status;

   // ensure rsandbox is installed
   if (!FilePath(rsandboxPath_).exists())
   {
      osWarnings << "Required executable rsandbox not found at: " << rsandboxPath_;
      return ProgramStatus(true, boost::system::errc::no_such_file_or_directory);
   }

   // parse launcher config so we can determine which port we need to use
   // for inter-plugin communication (for load balanced setups)
   if (!launcherConfigFile().empty())
   {
      job_launcher::useFileConfig(launcherConfigFile());
      rstudio::job_launcher::Config& config = rstudio::job_launcher::config();
      Error error = config.read();
      if (error)
      {
         LOG_ERROR(error);
         return ProgramStatus(true, EXIT_FAILURE);
      }
   }

   return status;
}

boost::posix_time::time_duration Options::nodeConnectionTimeout() const
{
   if (nodeConnectionTimeoutSeconds_ <= 0)
      return boost::posix_time::pos_infin;

   return boost::posix_time::seconds(nodeConnectionTimeoutSeconds_);
}

boost::posix_time::time_duration Options::streamIdleTimeout() const
{
   if (streamIdleTimeoutSeconds_ <= 0)
      return boost::posix_time::pos_infin;

   return boost::posix_time::seconds(streamIdleTimeoutSeconds_);
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
