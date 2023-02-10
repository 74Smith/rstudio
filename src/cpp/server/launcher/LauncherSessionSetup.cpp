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

#include "LauncherSessionSetup.hpp"

#include <boost/algorithm/string.hpp>
#include <core/Log.hpp>
#include <core/system/Environment.hpp>

#include "LauncherServer.hpp"
#include "LauncherOptions.hpp"

using namespace rstudio;
using namespace rstudio::core;

namespace rstudio {
namespace launcher {

// this method will always set the "targetEnvVar" in "env" to either 
// (1) the value of envVar, if it exists
// (2) the value of options().sessionExecPath(), if it exists
// (3) defaultPath, if defined
// (4) defaultExec on the PATH (the executable like "jupyter" or "code-server")
void setEditorExecutablePath(
   const std::string& envVar,
   const std::string& targetEnvVar,
   const std::string& defaultExec,
   const std::string& defaultPath,
   rstudio::core::system::Options *env
   )
{
   std::string serverPath = options().editorExecPath();
   std::string execPath = defaultExec;
   std::string currentEnvVar = core::system::getenv(envVar);

   if (!currentEnvVar.empty() && currentEnvVar != defaultExec && FilePath(currentEnvVar).exists()) {
      // prioritize custom path, if it exists
      execPath = currentEnvVar;

      if (!serverPath.empty() && serverPath != defaultExec) 
      {
         LOG_INFO_MESSAGE("Overriding editor executable path '" + serverPath + "' with '" + execPath + "' from environment variable '" + envVar + "'");
      }
      else 
      {
         LOG_INFO_MESSAGE("Using editor executable path '" + execPath + "' from environment variable '" + envVar +"'");
      }
   }
   else if (!serverPath.empty() && serverPath != defaultExec && FilePath(serverPath).exists())
   {
      // fall back to server-provided path, if it exists
      execPath = serverPath;

      if (!currentEnvVar.empty() && currentEnvVar != defaultExec)
      {
         LOG_INFO_MESSAGE("Using editor executable path '" + execPath + "' from server settings because '" + currentEnvVar + "' from environment variable '" + envVar + "' does not exist.");
      }
      else
      {
         LOG_INFO_MESSAGE("Using editor executable path '" + execPath + "' from server settings");
      }
   }
   else if(!defaultPath.empty() && FilePath(defaultPath).exists() )
   {
      // use our included code-server, if it exists
      execPath = defaultPath;
      LOG_INFO_MESSAGE("Using editor executable path '" + execPath + "' by default");
   }
   else
   {
      // otherwise use the PATH defaultPath (default / lowest priority behavior)
      LOG_INFO_MESSAGE("Using editor executable '" + execPath + "' from the PATH");
   }
   core::system::setenv(env, targetEnvVar, execPath);
}

void setAwsEnvironment(const std::string& roleArn,
                       const std::string& roleSessionName,
                       const core::FilePath& runtimeDir,
                       core::system::Options *env)
{
   if (roleArn.empty() || runtimeDir.isEmpty())
   {
      return;
   }
   // For details on AWS_WEB_IDENTITY_TOKEN_FILE and related environment
   // variables, see
   // https://docs.aws.amazon.com/cli/latest/userguide/cli-configure-envvars.html
   system::setenv(env, "AWS_ROLE_ARN", roleArn);
   system::setenv(env, "AWS_WEB_IDENTITY_TOKEN_FILE",
                  runtimeDir.completePath("id_token").getAbsolutePath());

   // This is optional and AWS will generate one automatically if not present.
   // Best practice is for it to identify the user.
   if (!roleSessionName.empty())
   {
      system::setenv(env, "AWS_ROLE_SESSION_NAME", roleSessionName);
   }

   LOG_INFO_MESSAGE("Setting AWS environment variables for use with role '" + roleArn + "'");
}

} // launcher namespace

} // rstudio namespace
