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

#include <iostream>

#include <boost/algorithm/string.hpp>
#include <boost/regex.hpp>

#include <core/ProgramOptions.hpp>

#include <core/system/Xdg.hpp>

#include <impls/Constants.hpp>
#include <impls/ProcessSpawning.hpp>
#include <impls/Util.hpp>

#include "Constants.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace std {
   using rstudio::job_launcher::impls::slurm::SlurmConstraint;
   std::ostream& operator<<(std::ostream& os, const SlurmConstraint& constraint)
   {
      return os << boost::replace_all_copy(constraint.Name, " ", "-") << "=" << constraint.Option;
   }

   std::istream& operator>>(std::istream& is, SlurmConstraint& constraint)
   {
      std::string val;
      is >> val;

      std::vector<std::string> keyPair;
      boost::split(keyPair, val, boost::is_any_of("="));
      if (keyPair.size() != 2)
      {
         is.setstate(ios_base::failbit);
         return is;
      }

      constraint.Name = boost::replace_all_copy(keyPair[0], "-", " ");
      constraint.Option = keyPair[1];
      return is;
   }
} // namespace std

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {


namespace {
}

Options& options()
{
   static Options instance;
   return instance;
}

Options::Options() :
    OptionsBase(core::system::xdg::systemConfigFile(kConfDefaultFile).getAbsolutePath())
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
      ("max-output-stream-seconds",
       value<unsigned int>(&maxOutputStreamSeconds_)->default_value(30),
       "the maximum amount of time to keep the output stream open after the job finishes, in seconds")
      ("max-output-file-wait-seconds",
       value<unsigned int>(&maxOutputFileSeconds_)->default_value(30),
       "the maximum amount of time to wait for the job output files to be created, in seconds")
      ("slurm-service-user",
       value<std::string>(&slurmServiceUser_)->default_value(kNoDefault),
       "the user to run slurm service commands as")
      ("profile-config",
       value<std::string>(&profileConfig_)->default_value(
          core::system::xdg::systemConfigFile(kProfilesDefaultFile).getAbsolutePath()),
       "the user to run slurm service commands as")
      ("user-storage-path",
       value<std::string>(&userStoragePath_)->default_value(kDefaultStoragePath),
       "the default storage path for slurm user output")
      ("slurm-bin-path",
       value<std::string>(&slurmBinPath_)->default_value(""),
       "the absolute path to where the slurm command line utilities are installed")
      ("unprivileged",
       value<bool>(&unprivileged_)->default_value(false),
       "unprivileged mode - may not change user, may attempt to run without root, no root required for child processes")
      ("rsandbox-path",
       value<std::string>(&rsandboxPath_)->default_value(kDefaultSandboxPath),
       "path to rsandbox executable")
      ("verbose-debug-logs",
       value<bool>(&verboseDebugLogs_)->default_value(false),
       "whether to enable verbose debug logging or not")
      ("enable-gpus",
       value<bool>(&enableGpus_)->default_value(false),
       "whether to allow users to request GPU resources when launching a job")
      ("gpu-types",
       value<std::set<std::string> >(&gpuTypes_)->default_value({}),
       "the types of GPUs available when requesting jobs - each type must match one of the GPU types available in the Slurm cluster exactly")
      ("enable-gres",
       value<bool>(&enableGres_)->default_value(false),
       "whether to allow users to request custom GRES resources when launching a job")
      ("constraints",
       value<std::set<SlurmConstraint> >(&constraints_)->default_value({}),
       "custom slurm options to expose when submitting a job")
      ("allow-requeue",
       value<bool>(&allowRequeue_)->default_value(false),
       "whether to allow jobs to be requeued by Slurm");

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

   return status;
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
