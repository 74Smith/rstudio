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

#include "Options.hpp"

#include <boost/thread.hpp>

#include <core/ProgramOptions.hpp>
#include <core/system/FileMode.hpp>

#include <launcher/ConfigConstants.hpp>
#include <launcher/plugins/Plugin.hpp>

#include <impls/Util.hpp>

#include "CommandExecutor.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

using namespace rstudio::core;

Options& options()
{
   static Options instance;
   return instance;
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
      (kConfigScratchPath,
       value<std::string>(&scratchPath_)->default_value("/var/lib/rstudio-launcher"),
       "scratch path where miscellaneous data is stored")
      ("useSSH",
       value<bool>(&useSSH_)->default_value(false),
       "whether or not to use SSH to connect to the Slurm Cluster")
      ("sshKeyPath",
       value<std::string>(&sshKeyPath_)->default_value(""),
       "the path to the private key to use for SSH connections")
      ("sshUser",
       value<std::string>(&sshUser_)->default_value(""),
       "user to connect over ssh with - must have permissions to control the Slurm cluster")
      ("sshHost",
       value<std::string>(&sshHost_)->default_value(""),
       "host that is a node in the target Slurm cluster")
      ("sshPort",
       value<unsigned int>(&sshPort_)->default_value(0),
       "the port to use for SSH connections to the SSH host");

   program_options::OptionsDescription optionsDesc("rstudio-slurm-launcher", configFile);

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

   // If using SSH, ensure that config values are valid.
   if (useSSH())
   {
      // Ensure SSH Key Path exists and is a file, unless it wasn't set, in which case SSH will
      // use it's own default.
      bool readable;
      Error error = core::system::isFileReadable(sshKeyPath(), &readable);
      if (!sshKeyPath_.empty() || !sshKeyPath().exists() || sshKeyPath().isDirectory() || !readable)
      {
         osWarnings << "Invalid SSH Key - please ensure that it exists and is a readable file." << std::endl;
         return ProgramStatus(true, boost::system::errc::no_such_file_or_directory);
      }
      if (error)
      {
         return ProgramStatus(true, error.code().value());
      }

      // Ensure SSH host is set.
      if (sshHost().empty())
      {
         osWarnings << "SSH Host is not specified - please ensure that SSH Host is set and "
                       "pointing to a node of the target Slurm cluster"
                    << std::endl;
         return ProgramStatus(true, boost::system::errc::invalid_argument);
      }

      // Test the SSH connection.
      CommandExecutor commandExecutor(sshHost(), sshUser(), sshKeyPath().absolutePath());
      std::string result;
      error = commandExecutor.execute("echo \"Test Connection\"", sshUser(), &result);
      if (error)
      {
         osWarnings << "An error occurred while attempting to connect to the SSH host - please"
                       " check your SSH configuration"
                    << std::endl;
         return ProgramStatus(true, error.code().value());
      }
   }

   return status;
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
