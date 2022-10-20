/*
 * LauncherSessionSetup.cpp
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


#include <iostream>
#include <stdio.h>

#include <boost/algorithm/string.hpp>
#include <boost/make_shared.hpp>

#include <core/CrashHandler.hpp>
#include <shared_core/Error.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>
#include <core/SocketRpc.hpp>
#include <core/DistributedEvents.hpp>

#include <core/r_util/REnvironment.hpp>
#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>

#include "LauncherServer.hpp"
#include "LauncherOptions.hpp"

using namespace rstudio;
using namespace rstudio::core;

namespace rstudio {
namespace launcher {

// default and hard-coded fallback paths
const std::string defaultCodeServerPath = "/usr/lib/rstudio-server/bin/code-server/bin/code-server";

// this method will always set the "targetEnvVar" in "env" to either 
// (1) the value of envVar, if it exists
// (2) the value of options().sessionExecPath(), if it exists
// (3) fallback
void setExecutablePathFromAllOptions(
   rstudio::core::system::Options *env,
   const std::string& envVar,
   const std::string& targetEnvVar,
   const std::string& defaultPath
   )
{
   std::string serverPath = options().sessionExecPath();

   std::string execPath = defaultPath;

   std::string currentEnvVar = core::system::getenv(envVar);
   if (currentEnvVar != "" && currentEnvVar != defaultPath && FilePath(currentEnvVar).exists()) {
      // prioritize custom path, if it exists
      execPath = currentEnvVar;

      if (serverPath != "" && serverPath != defaultPath) {
         LOG_INFO_MESSAGE("Overriding editor executable path '" + serverPath + "' with '" + execPath + "' from environment variable '" + envVar + "'");
      } else {
         LOG_INFO_MESSAGE("Using editor executable path '" + execPath + "' from environment variable '" + envVar +"'");
      }
   } else if (serverPath != "" && serverPath != defaultPath && FilePath(serverPath).exists()) {
      // fall back to server-provided path, if it exists
      execPath = serverPath;

      if (currentEnvVar != "" && currentEnvVar != defaultPath) {
         LOG_INFO_MESSAGE("Using editor executable path '" + execPath + "' from server settings because '" + currentEnvVar + "' from environment variable '" + envVar + "' does not exist.");
      } else {
         LOG_INFO_MESSAGE("Using editor executable path '" + execPath + "' from server settings");
      }
   } else if (defaultPath == "code-server" && FilePath(defaultCodeServerPath).exists() ) {
      // use our included code-server, if it exists
      execPath = defaultCodeServerPath;
      LOG_INFO_MESSAGE("Using editor executable path '" + execPath + "' by default");
   } else {
      // otherwise use the PATH defaultPath (default / lowest priority behavior)
      LOG_INFO_MESSAGE("Using editor executable '" + execPath + "' from the PATH");
   }
   core::system::setenv(env, targetEnvVar, execPath);
}

} // launcher namespace

} // rstudio namespace
