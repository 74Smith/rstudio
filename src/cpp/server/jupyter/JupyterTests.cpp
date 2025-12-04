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

#include <gtest/gtest.h>


namespace rstudio {
namespace server {
namespace jupyter {

TEST(JupyterTest, InvalidVersionDetectionDefaultsToConfigured)
{
   JupyterVersionInfo labInfo;
   labInfo.defaultVersion = "1.2.3";
   labInfo.friendlyName = "Lab";
   labInfo.jupyterCommand = "lab";
   labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
   labInfo.version = "auto";

   JupyterVersion labVersion(labInfo);
   EXPECT_TRUE(labVersion.isValid());
   EXPECT_TRUE(labVersion.versionMajor() == 1);
   EXPECT_TRUE(labVersion.versionMinor() == 2);
   EXPECT_TRUE(labVersion.versionPatch() == 3);

   JupyterVersionInfo notebookInfo;
   notebookInfo.defaultVersion = "2.4.5";
   notebookInfo.friendlyName = "Notebook";
   notebookInfo.jupyterCommand = "notebook";
   notebookInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
   notebookInfo.version = "auto";

   JupyterVersion notebookVersion(notebookInfo);
   EXPECT_TRUE(notebookVersion.isValid());
   EXPECT_TRUE(notebookVersion.versionMajor() == 2);
   EXPECT_TRUE(notebookVersion.versionMinor() == 4);
   EXPECT_TRUE(notebookVersion.versionPatch() == 5);
}

TEST(JupyterTest, SpecificVersionSpecificationsWork)
{
   JupyterVersionInfo labInfo;
   labInfo.version = "3.15.6";
   labInfo.friendlyName = "Lab";
   labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
   labInfo.jupyterCommand = "lab";

   JupyterVersion labVersion(labInfo);
   EXPECT_TRUE(labVersion.isValid());
   EXPECT_TRUE(labVersion.versionMajor() == 3);
   EXPECT_TRUE(labVersion.versionMinor() == 15);
   EXPECT_TRUE(labVersion.versionPatch() == 6);

   JupyterVersionInfo notebookInfo;
   notebookInfo.version = "154.13.6421";
   notebookInfo.friendlyName = "Notebook";
   notebookInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
   notebookInfo.jupyterCommand = "notebook";

   JupyterVersion notebookVersion(notebookInfo);
   EXPECT_TRUE(notebookVersion.isValid());
   EXPECT_TRUE(notebookVersion.versionMajor() == 154);
   EXPECT_TRUE(notebookVersion.versionMinor() == 13);
   EXPECT_TRUE(notebookVersion.versionPatch() == 6421);
}

TEST(JupyterTest, ShortVersionParsingWorks)
{
   JupyterVersionInfo labInfo;
   labInfo.version = "10.2";
   labInfo.friendlyName = "Lab";
   labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
   labInfo.jupyterCommand = "lab";

   JupyterVersion labVersion(labInfo);
   EXPECT_TRUE(labVersion.isValid());
   EXPECT_TRUE(labVersion.versionMajor() == 10);
   EXPECT_TRUE(labVersion.versionMinor() == 2);
   EXPECT_TRUE(labVersion.versionPatch() == 0);

   JupyterVersionInfo notebookInfo;
   notebookInfo.version = "5";
   notebookInfo.friendlyName = "Notebook";
   notebookInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
   notebookInfo.jupyterCommand = "notebook";

   JupyterVersion notebookVersion(notebookInfo);
   EXPECT_TRUE(notebookVersion.isValid());
   EXPECT_TRUE(notebookVersion.versionMajor() == 5);
   EXPECT_TRUE(notebookVersion.versionMinor() == 0);
   EXPECT_TRUE(notebookVersion.versionPatch() == 0);
}

TEST(JupyterTest, InvalidVersionStringGivesInvalidVersion)
{
   JupyterVersionInfo labInfo;
   labInfo.version = ".5d4-a3-invalid";
   labInfo.friendlyName = "Lab";
   labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
   labInfo.jupyterCommand = "lab";

   JupyterVersion labVersion(labInfo);
   EXPECT_TRUE(!labVersion.isValid());
}

TEST(JupyterTest, VersionComparisonsWork)
{
   JupyterVersionInfo labInfo;
   labInfo.version = "10.12.13";
   labInfo.friendlyName = "Lab";
   labInfo.jupyterExe = "/tmp/nonexistent-jupyter-exe";
   labInfo.jupyterCommand = "lab";

   JupyterVersion labVersion(labInfo);
   EXPECT_TRUE(labVersion.isValid());
   EXPECT_TRUE(labVersion == JupyterVersion(10, 12, 13));
   EXPECT_TRUE(labVersion < JupyterVersion(10, 12, 15));
   EXPECT_TRUE(labVersion < JupyterVersion(10, 15, 0));
   EXPECT_TRUE(labVersion < JupyterVersion(11, 12, 13));
   EXPECT_TRUE(labVersion <= JupyterVersion(10, 12, 13));
   EXPECT_TRUE(labVersion <= JupyterVersion(11, 12, 13));
   EXPECT_TRUE(labVersion > JupyterVersion(10, 12, 12));
   EXPECT_TRUE(labVersion > JupyterVersion(10, 11, 13));
   EXPECT_TRUE(labVersion > JupyterVersion(9, 12, 13));
   EXPECT_TRUE(labVersion >= JupyterVersion(10, 12, 13));
   EXPECT_TRUE(labVersion >= JupyterVersion(9, 12, 13));
}

TEST(JupyterTest, ValidInstallationWorksForEnvironmentVariable)
{
   // TODO: failure once we can unset the exe

   // create a temp file to represent jupyter
   core::FilePath tempFilePath;
   core::Error error = core::FilePath::tempFilePath(kJupyterExecutableName, tempFilePath);
   core::writeStringToFile(tempFilePath, "");
   EXPECT_TRUE(tempFilePath.exists());

   // set env var
   core::system::setenv(kJupyterPathEnvVar, tempFilePath.getAbsolutePath());

   EXPECT_TRUE(validInstallation());

   // cleanup
   core::system::unsetenv(kJupyterPathEnvVar);
   tempFilePath.removeIfExists();
}

TEST(JupyterTest, ValidInstallationWorksForPath)
{
   // TODO: failure once we can unset the exe

   // create directory
   core::FilePath tempFilePath;
   core::Error error = core::FilePath::tempFilePath(kJupyterExecutableName, tempFilePath);
   error = tempFilePath.ensureDirectory();
   EXPECT_TRUE(tempFilePath.exists());

   // create "binary" and ensure it is executable
   core::FilePath binPath = tempFilePath.completeChildPath(kJupyterExecutableName);
   core::writeStringToFile(binPath, "");
   binPath.changeFileMode("0777");
   EXPECT_TRUE(binPath.exists());

   std::string prevPath = core::system::getenv("PATH");
   core::system::setenv("PATH", tempFilePath.getAbsolutePath() + ":" + prevPath);

   EXPECT_TRUE(validInstallation());

   // cleanup
   tempFilePath.removeIfExists();
   core::system::setenv("PATH", prevPath);
}

} // namespace jupyter
} // namespace server
} // namespace rstudio
