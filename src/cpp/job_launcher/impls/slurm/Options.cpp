/*
* Options.cpp
*
* Copyright (C) 2020 by RStudio, PBC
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

using namespace rstudio::job_launcher::impls::slurm;

bool operator<(const GresType& lhs, const GresType& rhs)
{
   return lhs.Name < rhs.Name;
}

std::ostream& operator<<(std::ostream& outStream, const GresType& gresType)
{
   outStream << gresType.Name;

   switch (gresType.Type)
   {
      case GresCType::STRING:
      {
         outStream << ";STRING";
         break;
      }
      case GresCType::INTEGER:
      {
         outStream << ";INTEGER";
         break;
      }
      case GresCType::NUMBER:
      {
         outStream << ";NUMBER";
         break;
      }
      case GresCType::BOOL:
      {
         outStream << ";BOOL";
         break;
      }
      case GresCType::NONE:
      default:
      {
         break;
      }
   }

   return outStream;
}

std::istream& operator>>(std::istream& inpStream, GresType& outGresType)
{
   static const boost::regex strRegex("s(?:t(?:r(?:i(?:n(?:g)?)?)?)?)?", boost::regex::icase);
   static const boost::regex intRegex("i(?:n(?:t(?:e(?:g(?:e(?:r)?)?)?)?)?)?", boost::regex::icase);
   static const boost::regex numRegex("n(?:u(?:m(?:b(?:e(?:r)?)?)?)?)?", boost::regex::icase);
   static const boost::regex boolRegex("b(?:o(?:o(?:l(?:e(?:a(?:n)?)?)?)?)?)?", boost::regex::icase);

   std::string gresTypeStr;
   inpStream >> gresTypeStr;

   std::vector<std::string> splitStr;
   boost::split(splitStr, gresTypeStr, boost::is_any_of(";"));
   if ((splitStr.size() < 1) || (splitStr.size() > 2))
   {
      inpStream.setstate(std::ios_base::failbit);
      return inpStream;
   }
   
   outGresType.Name = boost::trim_copy(splitStr[0]);

   std::string typeStr;
   if (splitStr.size() > 1)
      typeStr = boost::trim_copy(splitStr[1]);


   if (typeStr.empty() || boost::regex_match(typeStr, strRegex))
      outGresType.Type = GresCType::STRING;
   else if (boost::regex_match(typeStr.begin(), typeStr.end(), intRegex))
      outGresType.Type = GresCType::INTEGER;
   else if (boost::regex_match(typeStr.begin(), typeStr.end(), numRegex))
      outGresType.Type = GresCType::NUMBER;
   else if (boost::regex_match(typeStr.begin(), typeStr.end(), boolRegex))
      outGresType.Type = GresCType::BOOL;
   else 
      inpStream.setstate(std::ios_base::failbit);

   return inpStream;
}

} // namespace std

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {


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
      ("enable-gpus",
       value<bool>(&enableGpus_)->default_value(false),
       "whether to allow users to request GPU resources when launching a job")
      ("gpu-types",
       value<std::set<std::string> >(&gpuTypes_)->default_value({}),
       "the types of GPUs available when requesting jobs - each type must match one of the GPU types available in the Slurm cluster exactly")
      ("enable-gres",
       value<bool>(&enableGres_)->default_value(false),
       "whether to allow users to request custom GRES resources when launching a job")
      ("gres-types",
       value<std::set<GresType> >(&gresTypes_)->default_value({}),
       "they types of custom GRES resources available when requesting jobs - each type must mach one of the GRES types available in the Slurm cluster exactly");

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
