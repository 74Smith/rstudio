/*
 * AdminOptions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include "AdminOptions.hpp"

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>

using namespace core ;

namespace server {
namespace admin {

Options& options()
{
   static Options instance ;
   return instance ;
}
   
ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options ;
   
   // admin
   options_description admin("admin");
   admin.add_options()
      ("admin-enabled",
       value<bool>(&enabled_),
       "enable server admin interface")
      ("admin-required-group",
       value<std::string>(&requiredGroup_)->default_value(""),
       "group membership required to access admin interface");

   // define program options (allow positional specification)
   program_options::OptionsDescription optionsDesc("rserver-admin");
   optionsDesc.commandLine.add(admin);
   optionsDesc.configFile.add(admin);

   // read options
   return core::program_options::read(optionsDesc, argc, argv);
}

} // namespace admin
} // namespace server
