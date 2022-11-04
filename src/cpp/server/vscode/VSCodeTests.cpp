/*
 * VSCodeTests.cpp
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

#include <server/vscode/VSCode.hpp>

#include <core/FileSerializer.hpp>
#include <core/system/Environment.hpp>
#include <core/system/System.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/Error.hpp>
#include <core/r_util/RSessionContext.hpp>

#include <tests/TestThat.hpp>


namespace rstudio {
namespace server {
namespace vscode {

test_context("VSCode")
{
   test_that("Invalid version detection defaults")
   {
      CodeServerVersionInfo info;
      info.defaultVersion = "1.2.3";
      info.codeServerExe = "/tmp/nonexistent-code-server-exe";
      info.version = "auto";

      CodeServerVersion version(info);
      CHECK(version.isValid());
      CHECK(version.versionMajor() == 1);
      CHECK(version.versionMinor() == 2);
      CHECK(version.versionPatch() == 3);
   }

   test_that("Specific version specifications work")
   {
      CodeServerVersionInfo info;
      info.version = "3.15.6";
      info.codeServerExe = "/tmp/nonexistent-code-server-exe";

      CodeServerVersion version(info);
      CHECK(version.isValid());
      CHECK(version.versionMajor() == 3);
      CHECK(version.versionMinor() == 15);
      CHECK(version.versionPatch() == 6);
   }

   test_that("Short version parsing is not allowed")
   {
      CodeServerVersionInfo info;
      info.version = "10.2";
      info.codeServerExe = "/tmp/nonexistent-code-server-exe";

      CodeServerVersion version(info);
      CHECK(!version.isValid());
   }

   test_that("Invalid version string parsing gives an invalid version")
   {
      CodeServerVersionInfo info;
      info.version = ".5d4-a3-invalid";
      info.codeServerExe = "/tmp/nonexistent-code-server-exe";

      CodeServerVersion version(info);
      CHECK(!version.isValid());
   }

   test_that("Version comparisons work")
   {
      CodeServerVersionInfo info;
      info.version = "10.12.13";
      info.codeServerExe = "/tmp/nonexistent-code-server-exe";

      CodeServerVersion version(info);
      CHECK(version.isValid());
      CHECK(version == CodeServerVersion(10, 12, 13));
      CHECK(version < CodeServerVersion(10, 12, 15));
      CHECK(version < CodeServerVersion(10, 15, 0));
      CHECK(version < CodeServerVersion(11, 12, 13));
      CHECK(version <= CodeServerVersion(10, 12, 13));
      CHECK(version <= CodeServerVersion(11, 12, 13));
      CHECK(version > CodeServerVersion(10, 12, 12));
      CHECK(version > CodeServerVersion(10, 11, 13));
      CHECK(version > CodeServerVersion(9, 12, 13));
      CHECK(version >= CodeServerVersion(10, 12, 13));
      CHECK(version >= CodeServerVersion(9, 12, 13));
   }

   test_that("Correct update flag returned based on version")
   {
      CodeServerVersionInfo info;
      info.version = "4.4.0";
      info.codeServerExe = "/tmp/nonexistent-code-server-exe";

      CodeServerVersion versionRecentCodeServer(info);
      CHECK(versionRecentCodeServer.disableUpdateSwitch() == "--disable-update-check");

      info.version = "3.2.0";
      CodeServerVersion versionAncientCodeServer(info);
      CHECK(versionAncientCodeServer.disableUpdateSwitch() == "--disable-updates");

      info.version = "3.7.3";
      CodeServerVersion versionMiddleAgeCodeServer(info);
      CHECK(versionMiddleAgeCodeServer.disableUpdateSwitch().empty());
   }

   test_that("Correct auth cookie name returned based on version")
   {
      CodeServerVersionInfo info;
      info.version = "4.4.0";
      info.codeServerExe = "/tmp/nonexistent-code-server-exe";

      CodeServerVersion versionVSCodeServer(info);
      CHECK(versionVSCodeServer.authKeyCookieName() == "code-server-session");

      info.version = "3.7.3";
      CodeServerVersion versionMiddleAgeCodeServer(info);
      CHECK(versionMiddleAgeCodeServer.authKeyCookieName() == "key");
   }

   test_that("Disable SSL flag set based on version")
   {
      CodeServerVersionInfo info;
      info.version = "4.4.0";
      info.codeServerExe = "/tmp/nonexistent-code-server-exe";

      CodeServerVersion versionVSCodeServer(info);
      CHECK(!versionVSCodeServer.disableSSL());

      info.version = "3.7.3";
      CodeServerVersion versionMiddleAgeCodeServer(info);
      CHECK(versionMiddleAgeCodeServer.disableSSL());
   }

   test_that("validInstallation works for configured exe")
   {
      // TODO: skipped because cannot dynamically set the exe
   }
   
   test_that("validInstallation works for default path")
   {
      // TODO: skipped because cannot parameterize...
   }

   test_that("validInstallation works for environment variable")
   {
      // TODO: failure once we can unset the exe

      // create a temp file to represent code-server
      core::FilePath tempFilePath;
      core::Error error = core::FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath);
      core::writeStringToFile(tempFilePath, "");
      expect_true(tempFilePath.exists());

      // set env var
      core::system::setenv(kVSCodePathEnvVar, tempFilePath.getAbsolutePath());

      CHECK(validInstallation());

      // cleanup
      core::system::unsetenv(kVSCodePathEnvVar);
      tempFilePath.removeIfExists();

   }

   test_that("validInstallation works for PATH")
   {
      // TODO: failure once we can unset the exe

      // create directory
      core::FilePath tempFilePath;
      core::Error error = core::FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath);
      error = tempFilePath.ensureDirectory();
      expect_true(tempFilePath.exists());

      // create "binary" and ensure it is executable
      core::FilePath binPath = tempFilePath.completeChildPath(kVSCodeExecutableName);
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

} // namespace vscode
} // namespace server
} // namespace rstudio
