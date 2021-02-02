/*
 * JupyterTests.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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
      CHECK(notebookVersion.versionMajor() == 2);
      CHECK(notebookVersion.versionMinor() == 4);
      CHECK(notebookVersion.versionPatch() == 5);
   }

   test_that("Specific version specifications work")
   {
      JupyterVersionInfo labInfo;
      labInfo.defaultVersion = "1.2.3";
      labInfo.version = "3.15.6";
      labInfo.friendlyName = "Lab";
      labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      labInfo.jupyterCommand = "lab";

      JupyterVersion labVersion(labInfo);
      CHECK(labVersion.versionMajor() == 3);
      CHECK(labVersion.versionMinor() == 15);
      CHECK(labVersion.versionPatch() == 6);

      JupyterVersionInfo notebookInfo;
      notebookInfo.defaultVersion = "2.3.4";
      notebookInfo.version = "154.13.6421";
      notebookInfo.friendlyName = "Notebook";
      notebookInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      notebookInfo.jupyterCommand = "notebook";

      JupyterVersion notebookVersion(notebookInfo);
      CHECK(notebookVersion.versionMajor() == 154);
      CHECK(notebookVersion.versionMinor() == 13);
      CHECK(notebookVersion.versionPatch() == 6421);
   }

   test_that("Short version parsing works")
   {
      JupyterVersionInfo labInfo;
      labInfo.defaultVersion = "1.2.3";
      labInfo.version = "10.2";
      labInfo.friendlyName = "Lab";
      labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      labInfo.jupyterCommand = "lab";

      JupyterVersion labVersion(labInfo);
      CHECK(labVersion.versionMajor() == 10);
      CHECK(labVersion.versionMinor() == 2);
      CHECK(labVersion.versionPatch() == 0);

      JupyterVersionInfo notebookInfo;
      notebookInfo.defaultVersion = "2.3.4";
      notebookInfo.version = "5";
      notebookInfo.friendlyName = "Notebook";
      notebookInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      notebookInfo.jupyterCommand = "notebook";

      JupyterVersion notebookVersion(notebookInfo);
      CHECK(notebookVersion.versionMajor() == 5);
      CHECK(notebookVersion.versionMinor() == 0);
      CHECK(notebookVersion.versionPatch() == 0);
   }

   test_that("Invalid version string parsing falls back to default")
   {
      JupyterVersionInfo labInfo;
      labInfo.defaultVersion = "10.12.13";
      labInfo.version = ".5d4-a3-invalid";
      labInfo.friendlyName = "Lab";
      labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      labInfo.jupyterCommand = "lab";

      JupyterVersion labVersion(labInfo);
      CHECK(labVersion.versionMajor() == 10);
      CHECK(labVersion.versionMinor() == 12);
      CHECK(labVersion.versionPatch() == 13);
   }

   test_that("Version comparisons work")
   {
      JupyterVersionInfo labInfo;
      labInfo.defaultVersion = "10.12.13";
      labInfo.version = ".5d4-a3-invalid";
      labInfo.friendlyName = "Lab";
      labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      labInfo.jupyterCommand = "lab";

      JupyterVersion labVersion(labInfo);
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
}

} // namespace jupyter
} // namespace server
} // namespace rstudio
