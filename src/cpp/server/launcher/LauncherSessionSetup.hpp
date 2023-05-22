/*
 * LauncherSessionSetup.hpp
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

#ifndef SESSION_LAUNCHER_SERVER_SETUP_HPP
#define SESSION_LAUNCHER_SERVER_SETUP_HPP

#include <boost/algorithm/string.hpp>
#include <core/Log.hpp>
#include <core/system/Environment.hpp>
#include <shared_core/FilePath.hpp>

#include "LauncherServer.hpp"
#include "LauncherOptions.hpp"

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
   );

// Inject AWS-related environment variables when appropriate.
void setAwsEnvironment(const std::string& roleArn,
                       const std::string& roleSessionName,
                       const core::FilePath& runtimeDir,
                       core::system::Options *env);

} // launcher namespace
} // rstudio namespace

#endif // SESSION_LAUNCHER_SERVER_SETUP_HPP
