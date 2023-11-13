/*
 * DbOptions.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include "DbOptions.hpp"

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>
#include <core/system/Environment.hpp>
#include <core/r_util/RVersionsPosix.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace db {

Options& options()
{
   static Options instance;
   return instance;
}
   
ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options;
   
   std::string entity;
   options_description db("db");
   db.add_options()
      ("command",
       value<std::string>(&command_),
       "command to run")
      ("entity",
       value<std::string>(&entity)->default_value(""),
       "entity to perform action on, either a user or a node ID")
      ("is-admin",
       value<bool>(&isAdmin_)->default_value(false),
       "when the entity is a user, whether or not the user should be an admin")
      ("role-arns",
       value<std::string>(&awsRoleArnString_)->default_value(""),
       "comma or pipe delimited list of AWS role ARNs to set for a user. This will overwrite Role ARNs provided via SSO, and Role ARNs provided via SSO will overwrite these Role ARNs at login")
      ("force",
       value<bool>(&force_)->default_value(false),
       "whether or not to force the command to run. Can only be used with the lock-user and unlock-user commands")
   ;
   
   // define program options (allow positional specification)
   program_options::OptionsDescription optionsDesc("rserver-db");
   optionsDesc.commandLine.add(db);
   optionsDesc.positionalOptions.add("command", 1);
   optionsDesc.positionalOptions.add("entity", 1);

   // read options
   ProgramStatus status = program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;

   // if the command is 'delete-node', the entity is a node; otherwise, it's a user
   if (!entity.empty() && boost::iequals(command_, "delete-node"))
      nodeId_ = entity;
   else
      user_ = entity;

   // return status
   return ProgramStatus::run();
}

} // namespace launcher
} // namespace rstudio
