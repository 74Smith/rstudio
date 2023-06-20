/*
 * ServerUserService.cpp
 *
 * Copyright (C) 2023 by RStudio, PBC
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

#include "ServerUserService.hpp"

#include <core/activation/Activation.hpp>
#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>

#include <core/LogOptions.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/PosixUser.hpp>
#include <core/system/Environment.hpp>

#include <server/ServerConstants.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPaths.hpp>
#include <server/ServerProcessMonitor.hpp>

#include <unistd.h>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace user_service {

namespace {

void registerUserServiceProcess()
{
   // pass user service args
   std::vector<std::string> args;
   args.push_back("serve");

   // don't use this right now
   // args.push_back(server::options().getOverlayOption(kUserAutoProvisioningEndpoint));

   // user-service requires database.conf in order to locate the database properly
   const std::string databaseConfigFile = options().databaseConfigFile();
   if (!databaseConfigFile.empty())
   {
      // I don't like this approach, since it means the user-service
      // also keeps track of a default value for this file, instead of us
      // just always passing in a truth for it
      args.push_back("--db-config-file");
      args.push_back(databaseConfigFile);
   }

   core::system::Options environment;
   core::system::xdg::forwardXdgEnvVars(&environment);
   log::forwardLogOptionsEnvVars(&environment);

   // register the user service executable with the process monitor
   FilePath userServicePath = getServerPathOption(kUserServicePath);
   processMonitor().registerProcess(userServicePath,
                                    args,
                                    environment,
                                    false);
}


} // anonymous namespace

Error initialize()
{
   // abort if the config has disabled the user service
   if (!getServerBoolOption(kUserAutoProvisioningEnabled))
   {
      LOG_DEBUG_MESSAGE("Not using auto provisioning");
      return Success();
   }

   // register the user service process
   LOG_DEBUG_MESSAGE("Registering user service");
   registerUserServiceProcess();

   return Success();
}

} // namespace user_service
} // namespace server
} // namespace rstudio

