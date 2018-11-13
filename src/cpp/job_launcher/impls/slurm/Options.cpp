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
      ("use-ssh",
       value<bool>(&useSSH_)->default_value(false),
       "whether or not to use SSH to connect sshUser()to the Slurm Cluster")
      ("ssh-key-path",
       value<std::string>(&sshKeyPath_)->default_value(""),
       "the path to the private key to use for SSH connections")
      ("ssh-user",
       value<std::string>(&sshUser_)->default_value(""),
       "user to connect over ssh with - must have permissions to control the Slurm cluster")
      ("ssh-host",
       value<std::string>(&sshHost_)->default_value(""),
       "host that is a node in the target Slurm cluster")
      ("ssh-port",
       value<unsigned int>(&sshPort_)->default_value(0),
       "the port to use for SSH connections to the SSH host")
      ("root-user",
       value<std::string>(&rootUser_)->default_value("root"),
       "the root user for running SSH commands");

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
      // Ensure SSH host is set.
      if (sshHost().empty())
      {
         osWarnings << "SSH Host is not specified - please ensure that SSH Host is set and "
                       "pointing to a node of the target Slurm cluster"
                    << std::endl;
         return ProgramStatus(true, boost::system::errc::invalid_argument);
      }

      // Test the SSH connection.
      Error error = restoreRoot();
      if (error)
      {
         osWarnings << "Error acquiring root privileges: " << error.summary() << std::endl;
         return ProgramStatus(true, error.code().value());
      }

      ProcessResult result;
      error = process_spawning::runCommand(
         process_spawning::buildSshCommand(
            "echo \"Test Connection\"",
            sshHost(),
            sshUser(),
            sshKeyPath(),
            sshPort()),
         rootUser(),
         &result);
      if (error || (result.exitStatus != 0) || (result.stdOut != "Test Connection"))
      {
         osWarnings << "An error occurred while attempting to connect to the SSH host - please"
                       " check your SSH configuration"
                    << std::endl;
         return ProgramStatus(true, error.code().value());
      } else
      {
         osWarnings << "ssh output: " << result.stdOut << std::endl;
      }

      if (!serverUser().empty())
      {
         error = temporarilyDropPriv(serverUser());
         if (error)
         {
            osWarnings << "Error releasing root privileges: " << error.summary() << std::endl;
            return ProgramStatus(true, error.code().value());
         }
      }
   }

   return status;
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
