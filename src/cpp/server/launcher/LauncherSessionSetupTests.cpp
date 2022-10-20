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
   void checkSetExecutablePathFromAllOptions(std::string expected) {
      r_util::SessionLaunchProfile profile;
      setExecutablePathFromAllOptions(&profile.config.environment, "WORKBENCH_JUPYTER_PATH", "JUPYTER_EXEC_COMMAND", "jupyter");
      std::string res = core::system::getenv(profile.config.environment, "JUPYTER_EXEC_COMMAND");
      expect_equal(res, expected);
   }

   test_context("setExecutablePathFromAllOptions")
   {
      test_that("uses default without any config")
      {
         checkSetExecutablePathFromAllOptions("jupyter");
      }

      test_that("ignores environment variable when set and not exists")
      {
         core::system::setenv("WORKBENCH_JUPYTER_PATH", "/does/not/exist/jupyter");
         checkSetExecutablePathFromAllOptions("jupyter");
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
         checkSetExecutablePathFromAllOptions(tempFilePath.getAbsolutePath());
         core::system::unsetenv("WORKBENCH_JUPYTER_PATH");

         // TODO: cleanup on exit
         tempFilePath.removeIfExists();
      }

      test_that("ignores command line when set and not exists")
      {
         options().setSessionExecPath("/does/not/exist/jupyter");
         checkSetExecutablePathFromAllOptions("jupyter");

         // TODO: cleanup on exit
         options().setSessionExecPath("");
      }

      test_that("uses command line when set and exists")
      {
         // create a temp file to represent jupyter
         FilePath tempFilePath;
         Error error = FilePath::tempFilePath("jupyter", tempFilePath);
         core::writeStringToFile(tempFilePath, "");
         expect_true(tempFilePath.exists());

         options().setSessionExecPath(tempFilePath.getAbsolutePath());

         checkSetExecutablePathFromAllOptions(tempFilePath.getAbsolutePath());

         // TODO: cleanup on exit
         options().setSessionExecPath("");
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
         options().setSessionExecPath(tempFilePath2.getAbsolutePath());

         checkSetExecutablePathFromAllOptions(tempFilePath.getAbsolutePath());

         // TODO: cleanup on exit
         core::system::unsetenv("WORKBENCH_JUPYTER_PATH");
         options().setSessionExecPath("");

         tempFilePath.removeIfExists();
         tempFilePath2.removeIfExists();
      }
   }
} // launcher namespace
} // rstudio namespace
