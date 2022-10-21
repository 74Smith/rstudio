/*
 * LauncherMainTests.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <tests/TestThat.hpp>

#include "LauncherSessionSetup.cpp"


#include <core/FileSerializer.hpp>
#include <core/system/Environment.hpp>
#include <core/system/System.hpp>
#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace launcher {

// TODO: add a test logger to check logging output?

// a small helper that exercises setExecutablePathFromAllOptions and checks expected output
void checkSetEditorExecutablePathJupyter(std::string expected) {
   rstudio::core::system::Options env;
   setEditorExecutablePath(&env, "WORKBENCH_JUPYTER_PATH", "JUPYTER_EXEC_COMMAND", "jupyter");
   std::string res = core::system::getenv(env, "JUPYTER_EXEC_COMMAND");
   expect_equal(res, expected);
}
void checkSetEditorExecutablePathCodeServer(std::string expected, std::string exec = "") {
   rstudio::core::system::Options env;
   setEditorExecutablePath(&env, "WORKBENCH_VSCODE_PATH", "VSCODE_EXEC_COMMAND", "code-server", exec);
   std::string res = core::system::getenv(env, "VSCODE_EXEC_COMMAND");
   expect_equal(res, expected);
}

test_context("setExecutablePathFromAllOptions")
{
   test_that("uses default without any config")
   {
      checkSetEditorExecutablePathJupyter("jupyter");
   }

   test_that("ignores environment variable when set and not exists")
   {
      core::system::setenv("WORKBENCH_JUPYTER_PATH", "/does/not/exist/jupyter");
      checkSetEditorExecutablePathJupyter("jupyter");
      core::system::unsetenv("WORKBENCH_JUPYTER_PATH");
   }

   test_that("uses environment variable when set and exists")
   {
      // create a temp file to represent jupyter
      FilePath tempFilePath;
      Error error = FilePath::tempFilePath("jupyter", tempFilePath);
      core::writeStringToFile(tempFilePath, "");
      expect_true(tempFilePath.exists());

      core::system::setenv("WORKBENCH_JUPYTER_PATH", tempFilePath.getAbsolutePath());
      checkSetEditorExecutablePathJupyter(tempFilePath.getAbsolutePath());
      core::system::unsetenv("WORKBENCH_JUPYTER_PATH");

      // TODO: cleanup on exit
      tempFilePath.removeIfExists();
   }

   test_that("ignores command line when set and not exists")
   {
      options().setEditorExecPath("/does/not/exist/jupyter");
      checkSetEditorExecutablePathJupyter("jupyter");

      // TODO: cleanup on exit
      options().setEditorExecPath("");
   }

   test_that("uses command line when set and exists")
   {
      // create a temp file to represent jupyter
      FilePath tempFilePath;
      Error error = FilePath::tempFilePath("jupyter", tempFilePath);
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
      FilePath tempFilePath;
      Error error = FilePath::tempFilePath("jupyter", tempFilePath);
      core::writeStringToFile(tempFilePath, "");
      expect_true(tempFilePath.exists());

      // create another temp file to represent jupyter
      FilePath tempFilePath2;
      Error error2 = FilePath::tempFilePath("jupyter", tempFilePath2);
      core::writeStringToFile(tempFilePath2, "");
      expect_true(tempFilePath2.exists());

      // tempFilePath should win
      core::system::setenv("WORKBENCH_JUPYTER_PATH", tempFilePath.getAbsolutePath());
      options().setEditorExecPath(tempFilePath2.getAbsolutePath());

      checkSetEditorExecutablePathJupyter(tempFilePath.getAbsolutePath());

      // TODO: cleanup on exit
      core::system::unsetenv("WORKBENCH_JUPYTER_PATH");
      options().setEditorExecPath("");

      tempFilePath.removeIfExists();
      tempFilePath2.removeIfExists();
   }


   test_that("code-server defaultPath is ignored if it does not exist")
   {
      checkSetEditorExecutablePathCodeServer("code-server", "/does/not/exist/code-server");
   }

   test_that("code-server defaultPath is used if it exists")
   {
      // create a temp file to represent code-server
      FilePath tempFilePath;
      Error error = FilePath::tempFilePath("code-server", tempFilePath);
      core::writeStringToFile(tempFilePath, "");
      expect_true(tempFilePath.exists());

      checkSetEditorExecutablePathCodeServer(tempFilePath.getAbsolutePath(), tempFilePath.getAbsolutePath());

      tempFilePath.removeIfExists();
   }

   test_that("code-server defaultPath is prioritized behind environment variable")
   {
      // create a temp file to represent code-server
      FilePath tempFilePath;
      Error error = FilePath::tempFilePath("code-server", tempFilePath);
      core::writeStringToFile(tempFilePath, "");
      expect_true(tempFilePath.exists());

      // create another temp file to represent code-server
      FilePath tempFilePath2;
      Error error2 = FilePath::tempFilePath("code-server", tempFilePath2);
      core::writeStringToFile(tempFilePath2, "");
      expect_true(tempFilePath2.exists());

      // set options and input
      core::system::setenv("WORKBENCH_VSCODE_PATH", tempFilePath.getAbsolutePath());

      // check
      checkSetEditorExecutablePathCodeServer(tempFilePath.getAbsolutePath(), tempFilePath2.getAbsolutePath());

      core::system::unsetenv("WORKBENCH_VSCODE_PATH");
      tempFilePath.removeIfExists();
      tempFilePath2.removeIfExists();
   }

   test_that("code-server defaultPath is prioritized behind command line")
   {
      // create a temp file to represent code-server
      FilePath tempFilePath;
      Error error = FilePath::tempFilePath("code-server", tempFilePath);
      core::writeStringToFile(tempFilePath, "");
      expect_true(tempFilePath.exists());

      // create another temp file to represent code-server
      FilePath tempFilePath2;
      Error error2 = FilePath::tempFilePath("code-server", tempFilePath2);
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
