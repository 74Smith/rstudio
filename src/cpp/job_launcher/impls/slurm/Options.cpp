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

#include "CommandUtils.hpp"
#include "Constants.hpp"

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
      ("slurm-service-user",
       value<std::string>(&slurmServiceUser_)->default_value(kNoDefault),
       "the user to run slurm service commands as")
      ("profile-config",
       value<std::string>(&profileConfig_)->default_value(kProfilesDefaultFile),
       "the user to run slurm service commands as")
      ("use-ssh",
       value<bool>(&useSSH_)->default_value(false),
       "whether or not to use SSH to connect sshUser()to the Slurm Cluster")
      ("ssh-command",
       value<std::string>(&sshCommand_)->default_value(kDefaultSshCommand),
       "the SSH command to use")
      ("ssh-key-path",
       value<std::string>(&sshKeyPath_)->default_value(kDefaultSshIdFilePostfix),
       "the path to the private key to use for SSH connections")
      ("ssh-host",
       value<std::string>(&sshHost_)->default_value(kNoDefault),
       "host that is a node in the target Slurm cluster")
      ("ssh-port",
       value<unsigned int>(&sshPort_)->default_value(0),
       "the port to use for SSH connections to the SSH host")
      ("root-user",
       value<std::string>(&rootUser_)->default_value(kDefaultRootUser),
       "the root user for running SSH commands")
      ("run-ssh-as-root",
       value<bool>(&runSshAsRoot_)->default_value(false),
       "whether to run SSH commands as the root user and delegate to the end user on the destination machine");

   program_options::OptionsDescription optionsDesc("rstudio-slurm-launcher", configFile);

   // register command line and file sources for config parsing
   optionsDesc.commandLine.add(program);
   optionsDesc.configFile.add(program);

   // read configuration
   ProgramStatus status = program_options::read(optionsDesc, argc, argv, false, true);
   if (status.exit())
      return status;

   if (slurmServiceUser().empty())
   {
      osWarnings << "Slurm Service User is not specified" << std::endl;
      return ProgramStatus(true, boost::system::errc::invalid_argument);
   }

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

      ProcessResult result;
      Error error = command_utils::runCommand(
         "echo",
         slurmServiceUser(),
         { "\"Test Connection\"" },
         &result);
      if (error || (result.exitStatus != 0))
      {
         osWarnings << "An error occurred while attempting to connect to the SSH host - please"
                       " check your SSH configuration"
                    << std::endl;
         return ProgramStatus(true, error.code().value());
      }
      else if (result.stdOut != "Test Connection\n")
      {
         osWarnings
            << "Unexpected ssh output: \""
            << result.stdOut
            << "\". Expected: \"Test Connection\n\"."
            << std::endl;
         return ProgramStatus(true, boost::system::errc::protocol_error);
      }
   }

   return status;
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
