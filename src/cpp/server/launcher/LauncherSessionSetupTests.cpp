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
      r_util::SessionLaunchProfile profile;
      setEditorExecutablePath(&profile.config.environment, "WORKBENCH_JUPYTER_PATH", "JUPYTER_EXEC_COMMAND", "jupyter");
      std::string res = core::system::getenv(profile.config.environment, "JUPYTER_EXEC_COMMAND");
      expect_equal(res, expected);
   }
   void checkSetEditorExecutablePathCodeServer(std::string expected) {
      r_util::SessionLaunchProfile profile;
      setEditorExecutablePath(&profile.config.environment, "WORKBENCH_VSCODE_PATH", "VSCODE_EXEC_COMMAND", "code-server");
      std::string res = core::system::getenv(profile.config.environment, "VSCODE_EXEC_COMMAND");
      expect_equal(res, expected);
   }

   // TODO: potentially problematic because it can destroy a meaningful binary...
   // TODO: potentially problematic because you cannot write some of these files as non-root?
   // TODO: clean up after...?
   void toggleDefaultPathExists(bool target, std::string defaultPath) {
      FilePath fp = FilePath(defaultPath);
      FilePath alt_fp = FilePath(defaultPath + "-off");
      if (target) {
         fp.getParent().ensureDirectory();
         if (fp.exists()) {
            // done
         } else {
            if (alt_fp.exists()) {
               alt_fp.move(fp);
            } else {
               core::writeStringToFile(fp, "");
            }
         }
      } else {
         if (fp.exists()) {
            if (alt_fp.exists()) {
               // TODO: check if one is an empty file. If not, preserve it?
               // right now, we just destroy the old one...
               alt_fp.removeIfExists();
               fp.move(alt_fp);
            } else {
               fp.move(alt_fp);
            }
         }  else {
            // already sufficient
         }
      }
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
         toggleDefaultPathExists(false, defaultCodeServerPath);
         expect_false(FilePath(defaultCodeServerPath).exists());
         checkSetEditorExecutablePathCodeServer("code-server");
      }

      test_that("code-server defaultPath is used if it exists")
      {
         toggleDefaultPathExists(true, defaultCodeServerPath);
         expect_true(FilePath(defaultCodeServerPath).exists());
         checkSetEditorExecutablePathCodeServer(defaultCodeServerPath);
      }

      test_that("code-server defaultPath is prioritized behind environment variable")
      {
         // create a temp file to represent code-server
         FilePath tempFilePath;
         Error error = FilePath::tempFilePath("code-server", tempFilePath);
         core::writeStringToFile(tempFilePath, "");
         expect_true(tempFilePath.exists());

         // set options and input
         core::system::setenv("WORKBENCH_VSCODE_PATH", tempFilePath.getAbsolutePath());

         toggleDefaultPathExists(true, defaultCodeServerPath);
         expect_true(FilePath(defaultCodeServerPath).exists());

         // check
         checkSetEditorExecutablePathCodeServer(tempFilePath.getAbsolutePath());

         core::system::unsetenv("WORKBENCH_VSCODE_PATH");
         tempFilePath.removeIfExists();
      }

      test_that("code-server defaultPath is prioritized behind command line")
      {
         // create a temp file to represent code-server
         FilePath tempFilePath;
         Error error = FilePath::tempFilePath("code-server", tempFilePath);
         core::writeStringToFile(tempFilePath, "");
         expect_true(tempFilePath.exists());

         // set options and input
         options().setEditorExecPath(tempFilePath.getAbsolutePath());

         toggleDefaultPathExists(true, defaultCodeServerPath);
         expect_true(FilePath(defaultCodeServerPath).exists());

         // check
         checkSetEditorExecutablePathCodeServer(tempFilePath.getAbsolutePath());

         // TODO: cleanup on exit
         options().setEditorExecPath("");
      }
   }
} // launcher namespace
} // rstudio namespace
