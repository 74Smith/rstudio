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
      CHECK(labVersion.majorVersion == 1);
      CHECK(labVersion.minorVersion == 2);
      CHECK(labVersion.patchVersion == 3);

      JupyterVersionInfo notebookInfo;
      notebookInfo.defaultVersion = "2.4.5";
      notebookInfo.friendlyName = "Notebook";
      notebookInfo.jupyterCommand = "notebook";
      notebookInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      notebookInfo.version = "auto";

      JupyterVersion notebookVersion(notebookInfo);
      CHECK(notebookVersion.majorVersion == 2);
      CHECK(notebookVersion.minorVersion == 4);
      CHECK(notebookVersion.patchVersion == 5);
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
      CHECK(labVersion.majorVersion == 3);
      CHECK(labVersion.minorVersion == 15);
      CHECK(labVersion.patchVersion == 6);

      JupyterVersionInfo notebookInfo;
      notebookInfo.defaultVersion = "2.3.4";
      notebookInfo.version = "154.13.6421";
      notebookInfo.friendlyName = "Notebook";
      notebookInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      notebookInfo.jupyterCommand = "notebook";

      JupyterVersion notebookVersion(notebookInfo);
      CHECK(notebookVersion.majorVersion == 154);
      CHECK(notebookVersion.minorVersion == 13);
      CHECK(notebookVersion.patchVersion == 6421);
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
      CHECK(labVersion.majorVersion == 10);
      CHECK(labVersion.minorVersion == 2);
      CHECK(labVersion.patchVersion == 0);

      JupyterVersionInfo notebookInfo;
      notebookInfo.defaultVersion = "2.3.4";
      notebookInfo.version = "5";
      notebookInfo.friendlyName = "Notebook";
      notebookInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
      notebookInfo.jupyterCommand = "notebook";

      JupyterVersion notebookVersion(notebookInfo);
      CHECK(notebookVersion.majorVersion == 5);
      CHECK(notebookVersion.minorVersion == 0);
      CHECK(notebookVersion.patchVersion == 0);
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
      CHECK(labVersion.majorVersion == 10);
      CHECK(labVersion.minorVersion == 12);
      CHECK(labVersion.patchVersion == 13);
   }
}

} // namespace jupyter
} // namespace server
} // namespace rstudio
