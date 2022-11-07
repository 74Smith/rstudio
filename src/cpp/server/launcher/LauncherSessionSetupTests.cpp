/*
 * LauncherSessionSetupTests.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <tests/TestThat.hpp>

#include "LauncherSessionSetup.hpp"
#include "LauncherOptions.hpp"

#include <core/FileSerializer.hpp>
#include <core/system/Environment.hpp>
#include <core/system/System.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/Error.hpp>

namespace rstudio {
namespace launcher {

// TODO: add a test logger to check logging output?

// a small helper that exercises setExecutablePathFromAllOptions and checks expected output
void checkSetEditorExecutablePathJupyter(std::string expected)
{
   rstudio::core::system::Options env;
   setEditorExecutablePath(kJupyterPathEnvVar, kJupyterExecEnvVar, kJupyterExecutableName,"",&env);
   std::string res = core::system::getenv(env, kJupyterExecEnvVar);
   expect_equal(res, expected);
}
void checkSetEditorExecutablePathCodeServer(std::string expected, std::string exec = "")
{
   rstudio::core::system::Options env;
   setEditorExecutablePath(kVSCodePathEnvVar, kVSCodeExecEnvVar, kVSCodeExecutableName, exec, &env);
   std::string res = core::system::getenv(env, kVSCodeExecEnvVar);
   expect_equal(res, expected);
}

test_context("setExecutablePathFromAllOptions")
{
   test_that("uses default without any config")
   {
      checkSetEditorExecutablePathJupyter(kJupyterExecutableName);
   }

   test_that("ignores environment variable when set and not exists")
   {
      core::system::setenv(kJupyterPathEnvVar, "/does/not/exist/jupyter");
      checkSetEditorExecutablePathJupyter(kJupyterExecutableName);
      core::system::unsetenv(kJupyterPathEnvVar);
   }

   test_that("uses environment variable when set and exists")
   {
      // create a temp file to represent jupyter
      core::FilePath tempFilePath;
      core::Error error = core::FilePath::tempFilePath(kJupyterExecutableName, tempFilePath);
      core::writeStringToFile(tempFilePath, "");
      expect_true(tempFilePath.exists());

      core::system::setenv(kJupyterPathEnvVar, tempFilePath.getAbsolutePath());
      checkSetEditorExecutablePathJupyter(tempFilePath.getAbsolutePath());
      core::system::unsetenv(kJupyterPathEnvVar);

      // TODO: cleanup on exit
      tempFilePath.removeIfExists();
   }

   test_that("ignores command line when set and not exists")
   {
      options().setEditorExecPath("/does/not/exist/jupyter");
      checkSetEditorExecutablePathJupyter(kJupyterExecutableName);

      // TODO: cleanup on exit
      options().setEditorExecPath("");
   }

   test_that("uses command line when set and exists")
   {
      // create a temp file to represent jupyter
      core::FilePath tempFilePath;
      core::Error error = core::FilePath::tempFilePath(kJupyterExecutableName, tempFilePath);
      core::writeStringToFile(tempFilePath, "");
      expect_true(tempFilePath.exists());

      options().setEditorExecPath(tempFilePath.getAbsolutePath());

      checkSetEditorExecutablePathJupyter(tempFilePath.getAbsolutePath());

      // TODO: cleanup on exit
      options().setEditorExecPath("");
      tempFilePath.removeIfExists();
   }
   
   test_that("prefers environment variable over command line when both exist")
   {
      // create a temp file to represent jupyter
      core::FilePath tempFilePath;
      core::Error error = core::FilePath::tempFilePath(kJupyterExecutableName, tempFilePath);
      core::writeStringToFile(tempFilePath, "");
      expect_true(tempFilePath.exists());

      // create another temp file to represent jupyter
      core::FilePath tempFilePath2;
      core::Error error2 = core::FilePath::tempFilePath(kJupyterExecutableName, tempFilePath2);
      core::writeStringToFile(tempFilePath2, "");
      expect_true(tempFilePath2.exists());

      // tempFilePath should win
      core::system::setenv(kJupyterPathEnvVar, tempFilePath.getAbsolutePath());
      options().setEditorExecPath(tempFilePath2.getAbsolutePath());

      checkSetEditorExecutablePathJupyter(tempFilePath.getAbsolutePath());

      // TODO: cleanup on exit
      core::system::unsetenv(kJupyterPathEnvVar);
      options().setEditorExecPath("");

      tempFilePath.removeIfExists();
      tempFilePath2.removeIfExists();
   }


   test_that("code-server defaultPath is ignored if it does not exist")
   {
      checkSetEditorExecutablePathCodeServer(kVSCodeExecutableName, "/does/not/exist/code-server");
   }

   test_that("code-server defaultPath is used if it exists")
   {
      // create a temp file to represent code-server
      core::FilePath tempFilePath;
      core::Error error = core::FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath);
      core::writeStringToFile(tempFilePath, "");
      expect_true(tempFilePath.exists());

      checkSetEditorExecutablePathCodeServer(tempFilePath.getAbsolutePath(), tempFilePath.getAbsolutePath());

      tempFilePath.removeIfExists();
   }

   test_that("code-server defaultPath is prioritized behind environment variable")
   {
      // create a temp file to represent code-server
      core::FilePath tempFilePath;
      core::Error error = core::FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath);
      core::writeStringToFile(tempFilePath, "");
      expect_true(tempFilePath.exists());

      // create another temp file to represent code-server
      core::FilePath tempFilePath2;
      core::Error error2 = core::FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath2);
      core::writeStringToFile(tempFilePath2, "");
      expect_true(tempFilePath2.exists());

      // set options and input
      core::system::setenv(kVSCodePathEnvVar, tempFilePath.getAbsolutePath());

      // check
      checkSetEditorExecutablePathCodeServer(tempFilePath.getAbsolutePath(), tempFilePath2.getAbsolutePath());

      core::system::unsetenv(kVSCodePathEnvVar);
      tempFilePath.removeIfExists();
      tempFilePath2.removeIfExists();
   }

   test_that("code-server defaultPath is prioritized behind command line")
   {
      // create a temp file to represent code-server
      core::FilePath tempFilePath;
      core::Error error = core::FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath);
      core::writeStringToFile(tempFilePath, "");
      expect_true(tempFilePath.exists());

      // create another temp file to represent code-server
      core::FilePath tempFilePath2;
      core::Error error2 = core::FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath2);
      core::writeStringToFile(tempFilePath2, "");
      expect_true(tempFilePath2.exists());

      // set options and input
      options().setEditorExecPath(tempFilePath.getAbsolutePath());

      // check
      checkSetEditorExecutablePathCodeServer(tempFilePath.getAbsolutePath(), tempFilePath2.getAbsolutePath());

      // TODO: cleanup on exit
      options().setEditorExecPath("");
      tempFilePath.removeIfExists();
      tempFilePath2.removeIfExists();
   }
} // test_context
} // launcher namespace
} // rstudio namespace
