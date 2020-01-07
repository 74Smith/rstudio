/*
 * Util.cpp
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

#include <impls/Util.hpp>

#include <core/ProgramOptions.hpp>

#include <launcher/ConfigConstants.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

using namespace rstudio::core;

std::string getConfigFileOption(int argc, char * const argv[])
{
   using namespace boost::program_options;

   std::string configFile;

   options_description configFileDesc("configFile");
   configFileDesc.add_options()
      (kConfigClusterConfigFile,
       value<std::string>(&configFile)->default_value(std::string()),
       "path to main plugin configuration file");

   program_options::OptionsDescription optionsDesc(argv[0]);
   optionsDesc.commandLine.add(configFileDesc);

   command_line_parser parser(argc, const_cast<char**>(argv));
   parser.options(configFileDesc);
   parser.allow_unregistered();

   variables_map vm ;
   parsed_options parsed = parser.run();
   store(parsed, vm);
   notify(vm);

   return configFile;
}

std::vector<ConfigProfile::Level> createUserProfileLevels(const std::vector<system::group::Group>& groups,
                                                          const std::string& userName)
{
   std::vector<ConfigProfile::Level> levels = {{0, std::string()},
                                               {2, userName}};

   for (const system::group::Group& group : groups)
   {
      levels.push_back({1, group.name});
   }

   return levels;
}

} // namespace impls
} // namespace job_launcher
} // namespace rstudio
