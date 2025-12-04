/*
 * LauncherSessionSetupTests.cpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <gtest/gtest.h>

#include "LauncherSessionSetup.hpp"
#include "LauncherOptions.hpp"

#include <core/FileSerializer.hpp>
#include <core/system/Environment.hpp>
#include <core/system/System.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/Error.hpp>
#include <core/r_util/RSessionContext.hpp>
#include <server_core/launcher/LauncherConstants.hpp>

namespace rstudio {
namespace server {
namespace launcher {

using namespace rstudio::core;

// TODO: add a test logger to check logging output?

// a small helper that exercises setExecutablePathFromAllOptions and checks expected output
void checkSetEditorExecutablePathJupyter(std::string expected)
{
   core::system::Options env;
   rstudio::launcher::setEditorExecutablePath(kJupyterPathEnvVar, kJupyterExecEnvVar, kJupyterExecutableName,"",&env);
   std::string res = core::system::getenv(env, kJupyterExecEnvVar);
   EXPECT_EQ(res, expected);
}

void checkSetEditorExecutablePathCodeServer(std::string expected, std::string exec = "")
{
   core::system::Options env;
   rstudio::launcher::setEditorExecutablePath(kVSCodePathEnvVar, kVSCodeExecEnvVar, kVSCodeExecutableName, exec, &env);
   std::string res = core::system::getenv(env, kVSCodeExecEnvVar);
   EXPECT_EQ(res, expected);
}

TEST(LauncherSessionSetupTest, UsesDefaultWithoutAnyConfig)
{
   checkSetEditorExecutablePathJupyter(kJupyterExecutableName);
}

TEST(LauncherSessionSetupTest, IgnoresEnvironmentVariableWhenSetAndNotExists)
{
   core::system::setenv(kJupyterPathEnvVar, "/does/not/exist/jupyter");
   checkSetEditorExecutablePathJupyter(kJupyterExecutableName);
   core::system::unsetenv(kJupyterPathEnvVar);
}

TEST(LauncherSessionSetupTest, UsesEnvironmentVariableWhenSetAndExists)
{
   // create a temp file to represent jupyter
   FilePath tempFilePath;
   Error error = FilePath::tempFilePath(kJupyterExecutableName, tempFilePath);
   core::writeStringToFile(tempFilePath, "");
   ASSERT_TRUE(tempFilePath.exists());

   core::system::setenv(kJupyterPathEnvVar, tempFilePath.getAbsolutePath());
   checkSetEditorExecutablePathJupyter(tempFilePath.getAbsolutePath());
   core::system::unsetenv(kJupyterPathEnvVar);

   tempFilePath.removeIfExists();
}

TEST(LauncherSessionSetupTest, IgnoresCommandLineWhenSetAndNotExists)
{
   rstudio::launcher::options().setEditorExecPath("/does/not/exist/jupyter");
   checkSetEditorExecutablePathJupyter(kJupyterExecutableName);

   rstudio::launcher::options().setEditorExecPath("");
}

TEST(LauncherSessionSetupTest, UsesCommandLineWhenSetAndExists)
{
   // create a temp file to represent jupyter
   FilePath tempFilePath;
   Error error = FilePath::tempFilePath(kJupyterExecutableName, tempFilePath);
   core::writeStringToFile(tempFilePath, "");
   ASSERT_TRUE(tempFilePath.exists());

   rstudio::launcher::options().setEditorExecPath(tempFilePath.getAbsolutePath());
   checkSetEditorExecutablePathJupyter(tempFilePath.getAbsolutePath());

   rstudio::launcher::options().setEditorExecPath("");
   tempFilePath.removeIfExists();
}

TEST(LauncherSessionSetupTest, PrefersEnvironmentVariableOverCommandLine)
{
   // create a temp file to represent jupyter
   FilePath tempFilePath;
   Error error = FilePath::tempFilePath(kJupyterExecutableName, tempFilePath);
   core::writeStringToFile(tempFilePath, "");
   ASSERT_TRUE(tempFilePath.exists());

   // create another temp file to represent jupyter
   FilePath tempFilePath2;
   Error error2 = FilePath::tempFilePath(kJupyterExecutableName, tempFilePath2);
   core::writeStringToFile(tempFilePath2, "");
   ASSERT_TRUE(tempFilePath2.exists());

   // tempFilePath should win
   core::system::setenv(kJupyterPathEnvVar, tempFilePath.getAbsolutePath());
   rstudio::launcher::options().setEditorExecPath(tempFilePath2.getAbsolutePath());

   checkSetEditorExecutablePathJupyter(tempFilePath.getAbsolutePath());

   core::system::unsetenv(kJupyterPathEnvVar);
   rstudio::launcher::options().setEditorExecPath("");

   tempFilePath.removeIfExists();
   tempFilePath2.removeIfExists();
}

TEST(LauncherSessionSetupTest, CodeServerDefaultPathIsIgnoredIfNotExists)
{
   checkSetEditorExecutablePathCodeServer(kVSCodeExecutableName, "/does/not/exist/code-server");
}

TEST(LauncherSessionSetupTest, CodeServerDefaultPathIsUsedIfExists)
{
   // create a temp file to represent code-server
   FilePath tempFilePath;
   Error error = FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath);
   core::writeStringToFile(tempFilePath, "");
   ASSERT_TRUE(tempFilePath.exists());

   checkSetEditorExecutablePathCodeServer(tempFilePath.getAbsolutePath(), tempFilePath.getAbsolutePath());

   tempFilePath.removeIfExists();
}

TEST(LauncherSessionSetupTest, EnvVarPrioritizedOverCodeServerDefault)
{
   // create a temp file to represent code-server
   FilePath tempFilePath;
   Error error = FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath);
   core::writeStringToFile(tempFilePath, "");
   ASSERT_TRUE(tempFilePath.exists());

   // create another temp file to represent code-server
   FilePath tempFilePath2;
   Error error2 = FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath2);
   core::writeStringToFile(tempFilePath2, "");
   ASSERT_TRUE(tempFilePath2.exists());

   // set options and input
   core::system::setenv(kVSCodePathEnvVar, tempFilePath.getAbsolutePath());

   // check
   checkSetEditorExecutablePathCodeServer(tempFilePath.getAbsolutePath(), tempFilePath2.getAbsolutePath());

   core::system::unsetenv(kVSCodePathEnvVar);
   tempFilePath.removeIfExists();
   tempFilePath2.removeIfExists();
}

TEST(LauncherSessionSetupTest, CommandLinePrioritizedOverCodeServerDefault)
{
   // create a temp file to represent code-server
   FilePath tempFilePath;
   Error error = FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath);
   core::writeStringToFile(tempFilePath, "");
   ASSERT_TRUE(tempFilePath.exists());

   // create another temp file to represent code-server
   FilePath tempFilePath2;
   Error error2 = FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath2);
   core::writeStringToFile(tempFilePath2, "");
   ASSERT_TRUE(tempFilePath2.exists());

   // set options and input
   rstudio::launcher::options().setEditorExecPath(tempFilePath.getAbsolutePath());

   // check
   checkSetEditorExecutablePathCodeServer(tempFilePath.getAbsolutePath(), tempFilePath2.getAbsolutePath());

   rstudio::launcher::options().setEditorExecPath("");
   tempFilePath.removeIfExists();
   tempFilePath2.removeIfExists();
}

} // namespace launcher
} // namespace server
} // namespace rstudio