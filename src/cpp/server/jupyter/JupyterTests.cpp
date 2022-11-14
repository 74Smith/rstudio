/*
 * JupyterTests.cpp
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

#include <server/jupyter/Jupyter.hpp>

#include <core/FileSerializer.hpp>
#include <core/system/Environment.hpp>
#include <core/system/System.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/Error.hpp>
#include <core/r_util/RSessionContext.hpp>

#include <tests/TestThat.hpp>


namespace rstudio {
namespace server {
namespace jupyter {

test_context("Jupyter")
{
   test_that("Invalid version detection defaults")
   {
      JupyterVersionInfo labInfo;
      labInfo.defaultVersion = "1.2.3";
      labInfo.friendlyName = "Lab";
      labInfo.jupyterCommand = "lab";
      labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      labInfo.version = "auto";

      JupyterVersion labVersion(labInfo);
      CHECK(labVersion.isValid());
      CHECK(labVersion.versionMajor() == 1);
      CHECK(labVersion.versionMinor() == 2);
      CHECK(labVersion.versionPatch() == 3);

      JupyterVersionInfo notebookInfo;
      notebookInfo.defaultVersion = "2.4.5";
      notebookInfo.friendlyName = "Notebook";
      notebookInfo.jupyterCommand = "notebook";
      notebookInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      notebookInfo.version = "auto";

      JupyterVersion notebookVersion(notebookInfo);
      CHECK(notebookVersion.isValid());
      CHECK(notebookVersion.versionMajor() == 2);
      CHECK(notebookVersion.versionMinor() == 4);
      CHECK(notebookVersion.versionPatch() == 5);
   }

   test_that("Specific version specifications work")
   {
      JupyterVersionInfo labInfo;
      labInfo.version = "3.15.6";
      labInfo.friendlyName = "Lab";
      labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      labInfo.jupyterCommand = "lab";

      JupyterVersion labVersion(labInfo);
      CHECK(labVersion.isValid());
      CHECK(labVersion.versionMajor() == 3);
      CHECK(labVersion.versionMinor() == 15);
      CHECK(labVersion.versionPatch() == 6);

      JupyterVersionInfo notebookInfo;
      notebookInfo.version = "154.13.6421";
      notebookInfo.friendlyName = "Notebook";
      notebookInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      notebookInfo.jupyterCommand = "notebook";

      JupyterVersion notebookVersion(notebookInfo);
      CHECK(notebookVersion.isValid());
      CHECK(notebookVersion.versionMajor() == 154);
      CHECK(notebookVersion.versionMinor() == 13);
      CHECK(notebookVersion.versionPatch() == 6421);
   }

   test_that("Short version parsing works")
   {
      JupyterVersionInfo labInfo;
      labInfo.version = "10.2";
      labInfo.friendlyName = "Lab";
      labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      labInfo.jupyterCommand = "lab";

      JupyterVersion labVersion(labInfo);
      CHECK(labVersion.isValid());
      CHECK(labVersion.versionMajor() == 10);
      CHECK(labVersion.versionMinor() == 2);
      CHECK(labVersion.versionPatch() == 0);

      JupyterVersionInfo notebookInfo;
      notebookInfo.version = "5";
      notebookInfo.friendlyName = "Notebook";
      notebookInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      notebookInfo.jupyterCommand = "notebook";

      JupyterVersion notebookVersion(notebookInfo);
      CHECK(notebookVersion.isValid());
      CHECK(notebookVersion.versionMajor() == 5);
      CHECK(notebookVersion.versionMinor() == 0);
      CHECK(notebookVersion.versionPatch() == 0);
   }

   test_that("Invalid version string parsing gives an invalid version")
   {
      JupyterVersionInfo labInfo;
      labInfo.version = ".5d4-a3-invalid";
      labInfo.friendlyName = "Lab";
      labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      labInfo.jupyterCommand = "lab";

      JupyterVersion labVersion(labInfo);
      CHECK(!labVersion.isValid());
   }

   test_that("Version comparisons work")
   {
      JupyterVersionInfo labInfo;
      labInfo.version = "10.12.13";
      labInfo.friendlyName = "Lab";
      labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      labInfo.jupyterCommand = "lab";

      JupyterVersion labVersion(labInfo);
      CHECK(labVersion.isValid());
      CHECK(labVersion == JupyterVersion(10, 12, 13));
      CHECK(labVersion < JupyterVersion(10, 12, 15));
      CHECK(labVersion < JupyterVersion(10, 15, 0));
      CHECK(labVersion < JupyterVersion(11, 12, 13));
      CHECK(labVersion <= JupyterVersion(10, 12, 13));
      CHECK(labVersion <= JupyterVersion(11, 12, 13));
      CHECK(labVersion > JupyterVersion(10, 12, 12));
      CHECK(labVersion > JupyterVersion(10, 11, 13));
      CHECK(labVersion > JupyterVersion(9, 12, 13));
      CHECK(labVersion >= JupyterVersion(10, 12, 13));
      CHECK(labVersion >= JupyterVersion(9, 12, 13));
   } 

   test_that("validInstallation works for configured exe")
   {
      // TODO: skipped because cannot dynamically set the exe
   }
   
   test_that("validInstallation works for environment variable")
   {
      // TODO: failure once we can unset the exe

      // create a temp file to represent jupyter
      core::FilePath tempFilePath;
      core::Error error = core::FilePath::tempFilePath(kJupyterExecutableName, tempFilePath);
      core::writeStringToFile(tempFilePath, "");
      expect_true(tempFilePath.exists());

      // set env var
      core::system::setenv(kJupyterPathEnvVar, tempFilePath.getAbsolutePath());

      CHECK(validInstallation());

      // cleanup
      core::system::unsetenv(kJupyterPathEnvVar);
      tempFilePath.removeIfExists();
   }

   test_that("validInstallation works for PATH")
   {
      // TODO: failure once we can unset the exe

      // create directory
      core::FilePath tempFilePath;
      core::Error error = core::FilePath::tempFilePath(kJupyterExecutableName, tempFilePath);
      error = tempFilePath.ensureDirectory();
      expect_true(tempFilePath.exists());

      // create "binary" and ensure it is executable
      core::FilePath binPath = tempFilePath.completeChildPath(kJupyterExecutableName);
      core::writeStringToFile(binPath, "");
      binPath.changeFileMode("0777");
      expect_true(binPath.exists());

      std::string prevPath = core::system::getenv("PATH");
      core::system::setenv("PATH", tempFilePath.getAbsolutePath() + ":" + prevPath);

      CHECK(validInstallation());

      // cleanup
      tempFilePath.removeIfExists();
      core::system::setenv("PATH", prevPath);
   }
}

} // namespace jupyter
} // namespace server
} // namespace rstudio
