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

#include <impls/ProcessSpawning.hpp>
#include <impls/Util.hpp>

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {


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

   // If using SSH, ensure that config values are valid.
   if (useSSH())
   {
      // Ensure SSH Key Path exists and is a file, unless it wasn't set, in which case SSH will
      // use it's own default.
      FilePath sshKeyFilePath = FilePath(sshKeyPath());
      bool readable = false;
      Error error = core::system::isFileReadable(sshKeyFilePath, &readable);
      if (error)
      {
         return ProgramStatus(true, error.code().value());
      }
      if (!sshKeyPath().empty() || !sshKeyFilePath.exists() || sshKeyFilePath.isDirectory() || !readable)
      {
         osWarnings << "Invalid SSH Key - please ensure that it exists and is a readable file." << std::endl;
         return ProgramStatus(true, boost::system::errc::no_such_file_or_directory);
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
      ProcessResult result;
      error = process_spawning::runCommand(
         process_spawning::buildSshCommand(
            "echo \"Test Connection\"",
            sshHost(),
            sshUser(),
            sshKeyPath(),
            sshPort()),
         sshUser(),
         &result);
      if (error || (result.exitStatus != 0) || (result.stdOut != "Test Connection"))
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
