/*
 * LauncherCommandLineOptions.cpp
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

#include <launcher/LauncherCommandLineOptions.hpp>

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>

namespace rstudio {
namespace job_launcher {

using namespace rstudio::core;

CommandLineOptions& options()
{
   static CommandLineOptions instance;
   return instance;
}

ProgramStatus CommandLineOptions::read(int argc,
                                       char * const argv[],
                                       std::ostream& osWarnings)
{
   using namespace boost::program_options;

   options_description options("Options");
   options.add_options()
      ("version",
       bool_switch(&checkVersion_)->default_value(false),
       "gets the version of the launcher API")
      ("launcher-config-file",
       value<std::string>(&configFile_)->default_value(std::string()),
       "optional path to launcher config file");

   positional_options_description positionalOptions;
   positionalOptions.add("launcher-config-file", 1);

   // define program options
   program_options::OptionsDescription optionsDesc("rstudio-launcher");
   optionsDesc.commandLine.add(options);
   optionsDesc.positionalOptions = positionalOptions;

   // read options
   bool help = false;
   ProgramStatus status = core::program_options::read(optionsDesc,
                                                      argc,
                                                      argv,
                                                      &help);

   // terminate if this was a help request
   if (help)
      return ProgramStatus::exitSuccess();

   return status;
}

} // namespace job_launcher
} // namespace rstudio
