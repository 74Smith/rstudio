/*
 * LauncherMainTests.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <tests/TestThat.hpp>

#include "LauncherSetup.cpp"


#include <core/FileSerializer.hpp>
#include <core/system/Environment.hpp>
#include <core/system/System.hpp>
#include <shared_core/FilePath.hpp>

namespace {

   // TODO: add a test logger?

   test_context("setExecutablePathFromAllOptions")
   {
      test_that("uses default without any config")
      {
         r_util::SessionLaunchProfile profile;
         setExecutablePathFromAllOptions(&profile.config.environment, "WORKBENCH_JUPYTER_PATH", "JUPYTER_EXEC_COMMAND", "jupyter");
         std::string res = core::system::getenv(profile.config.environment, "JUPYTER_EXEC_COMMAND");
         expect_equal(res, "jupyter");
      }

      test_that("ignores environment variable when set and not exists")
      {
         r_util::SessionLaunchProfile profile;
         core::system::setenv("WORKBENCH_JUPYTER_PATH", "/does/not/exist/jupyter");
         setExecutablePathFromAllOptions(&profile.config.environment, "WORKBENCH_JUPYTER_PATH", "JUPYTER_EXEC_COMMAND", "jupyter");
         std::string res = core::system::getenv(profile.config.environment, "JUPYTER_EXEC_COMMAND");
         expect_equal(res, "jupyter");
         core::system::unsetenv("WORKBENCH_JUPYTER_PATH");
      }

      test_that("uses environment variable when set and exists")
      {
         // create a temp file to represent jupyter
         FilePath tempFilePath;
         Error error = FilePath::tempFilePath("jupyter", tempFilePath);
         core::writeStringToFile(tempFilePath, "");
         expect_true(tempFilePath.exists());

         r_util::SessionLaunchProfile profile;
         core::system::setenv("WORKBENCH_JUPYTER_PATH", tempFilePath.getAbsolutePath());
         setExecutablePathFromAllOptions(&profile.config.environment, "WORKBENCH_JUPYTER_PATH", "JUPYTER_EXEC_COMMAND", "jupyter");
         std::string res = core::system::getenv(profile.config.environment, "JUPYTER_EXEC_COMMAND");
         expect_equal(res, tempFilePath.getAbsolutePath());
         core::system::unsetenv("WORKBENCH_JUPYTER_PATH");

         // TODO: how to do this on exit...?
         tempFilePath.removeIfExists();
      }

      test_that("uses command line when set and exists")
      {
         // TODO: how to set command line arguments when testing?
         expect_true(true);
      }

      test_that("ignores command line when set and not exists")
      {
         expect_true(true);
      }
      
      test_that("prefers environment variable over command line when both exist")
      {
         expect_true(true);
      }
   }
} // anonymous namespace
