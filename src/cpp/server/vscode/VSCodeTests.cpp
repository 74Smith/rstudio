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

#include <gtest/gtest.h>

#include <server/vscode/VSCode.hpp>

#include <core/FileSerializer.hpp>
#include <core/system/Environment.hpp>
#include <core/system/System.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/Error.hpp>
#include <core/r_util/RSessionContext.hpp>

namespace rstudio {
namespace server {
namespace vscode {

TEST(VSCodeTest, InvalidVersionDetectionDefaults)
{
   CodeServerVersionInfo info;
   info.defaultVersion = "1.2.3";
   info.codeServerExe = "/tmp/nonexistent-code-server-exe";
   info.version = "auto";

   CodeServerVersion version(info);
   EXPECT_TRUE(version.isValid());
   EXPECT_EQ(version.versionMajor(), 1);
   EXPECT_EQ(version.versionMinor(), 2);
   EXPECT_EQ(version.versionPatch(), 3);
}

TEST(VSCodeTest, SpecificVersionSpecificationsWork)
{
   CodeServerVersionInfo info;
   info.version = "3.15.6";
   info.codeServerExe = "/tmp/nonexistent-code-server-exe";

   CodeServerVersion version(info);
   EXPECT_TRUE(version.isValid());
   EXPECT_EQ(version.versionMajor(), 3);
   EXPECT_EQ(version.versionMinor(), 15);
   EXPECT_EQ(version.versionPatch(), 6);
}

TEST(VSCodeTest, ShortVersionParsingIsNotAllowed)
{
   CodeServerVersionInfo info;
   info.version = "10.2";
   info.codeServerExe = "/tmp/nonexistent-code-server-exe";

   CodeServerVersion version(info);
   EXPECT_FALSE(version.isValid());
}

TEST(VSCodeTest, InvalidVersionStringParsingGivesInvalidVersion)
{
   CodeServerVersionInfo info;
   info.version = ".5d4-a3-invalid";
   info.codeServerExe = "/tmp/nonexistent-code-server-exe";

   CodeServerVersion version(info);
   EXPECT_FALSE(version.isValid());
}

TEST(VSCodeTest, VersionComparisonsWork)
{
   CodeServerVersionInfo info;
   info.version = "10.12.13";
   info.codeServerExe = "/tmp/nonexistent-code-server-exe";

   CodeServerVersion version(info);
   EXPECT_TRUE(version.isValid());
   EXPECT_EQ(version, CodeServerVersion(10, 12, 13));
   EXPECT_LT(version, CodeServerVersion(10, 12, 15));
   EXPECT_LT(version, CodeServerVersion(10, 15, 0));
   EXPECT_LT(version, CodeServerVersion(11, 12, 13));
   EXPECT_LE(version, CodeServerVersion(10, 12, 13));
   EXPECT_LE(version, CodeServerVersion(11, 12, 13));
   EXPECT_GT(version, CodeServerVersion(10, 12, 12));
   EXPECT_GT(version, CodeServerVersion(10, 11, 13));
   EXPECT_GT(version, CodeServerVersion(9, 12, 13));
   EXPECT_GE(version, CodeServerVersion(10, 12, 13));
   EXPECT_GE(version, CodeServerVersion(9, 12, 13));
}

TEST(VSCodeTest, CorrectUpdateFlagReturnedBasedOnVersion)
{
   CodeServerVersionInfo info;
   info.version = "4.4.0";
   info.codeServerExe = "/tmp/nonexistent-code-server-exe";

   CodeServerVersion versionRecentCodeServer(info);
   EXPECT_EQ(versionRecentCodeServer.disableUpdateSwitch(), "--disable-update-check");

   info.version = "3.2.0";
   CodeServerVersion versionAncientCodeServer(info);
   EXPECT_EQ(versionAncientCodeServer.disableUpdateSwitch(), "--disable-updates");

   info.version = "3.7.3";
   CodeServerVersion versionMiddleAgeCodeServer(info);
   EXPECT_TRUE(versionMiddleAgeCodeServer.disableUpdateSwitch().empty());
}

TEST(VSCodeTest, CorrectAuthCookieNameReturnedBasedOnVersion)
{
   CodeServerVersionInfo info;
   info.version = "4.4.0";
   info.codeServerExe = "/tmp/nonexistent-code-server-exe";

   CodeServerVersion versionVSCodeServer(info);
   EXPECT_EQ(versionVSCodeServer.authKeyCookieName(), "code-server-session");

   info.version = "3.7.3";
   CodeServerVersion versionMiddleAgeCodeServer(info);
   EXPECT_EQ(versionMiddleAgeCodeServer.authKeyCookieName(), "key");
}

TEST(VSCodeTest, ValidInstallationWorksForEnvironmentVariable)
{
   // create a temp file to represent code-server
   core::FilePath tempFilePath;
   core::Error error = core::FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath);
   core::writeStringToFile(tempFilePath, "");
   ASSERT_TRUE(tempFilePath.exists());

   // set env var
   core::system::setenv(kVSCodePathEnvVar, tempFilePath.getAbsolutePath());

   EXPECT_TRUE(validInstallation());

   // cleanup
   core::system::unsetenv(kVSCodePathEnvVar);
   tempFilePath.removeIfExists();
}

TEST(VSCodeTest, ValidInstallationWorksForPATH)
{
   // create directory
   core::FilePath tempFilePath;
   core::Error error = core::FilePath::tempFilePath(kVSCodeExecutableName, tempFilePath);
   error = tempFilePath.ensureDirectory();
   ASSERT_TRUE(tempFilePath.exists());

   // create "binary" and ensure it is executable
   core::FilePath binPath = tempFilePath.completeChildPath(kVSCodeExecutableName);
   core::writeStringToFile(binPath, "");
   binPath.changeFileMode("0777");
   ASSERT_TRUE(binPath.exists());

   std::string prevPath = core::system::getenv("PATH");
   core::system::setenv("PATH", tempFilePath.getAbsolutePath() + ":" + prevPath);

   EXPECT_TRUE(validInstallation());

   // cleanup
   tempFilePath.removeIfExists();
   core::system::setenv("PATH", prevPath);
}

} // namespace vscode
} // namespace server
} // namespace rstudio
