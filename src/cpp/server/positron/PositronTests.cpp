/*
 * PositronTests.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <gtest/gtest.h>

#include <server/positron/Positron.hpp>

#include <core/FileSerializer.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace positron {

TEST(PositronVersionTest, InvalidVersionDetectionDefaults)
{
   PositronVersionInfo info;
   info.defaultVersion = "2026.03.0 build 47";
   info.positronExe = "/tmp/nonexistent-positron-exe";
   info.version = "auto";

   PositronVersion version(info);
   EXPECT_TRUE(version.isValid());
   EXPECT_EQ(version.versionYear(), 2026);
   EXPECT_EQ(version.versionMonth(), 3);
   EXPECT_EQ(version.versionPatch(), 0);
   EXPECT_EQ(version.versionBuildNo(), 47);
}

TEST(PositronVersionTest, SpecificVersionWorks)
{
   PositronVersionInfo info;
   info.version = "2026.05.1 build 100";
   info.positronExe = "/tmp/nonexistent-positron-exe";

   PositronVersion version(info);
   EXPECT_TRUE(version.isValid());
   EXPECT_EQ(version.versionYear(), 2026);
   EXPECT_EQ(version.versionMonth(), 5);
   EXPECT_EQ(version.versionPatch(), 1);
   EXPECT_EQ(version.versionBuildNo(), 100);
}

TEST(PositronVersionTest, InvalidVersionStringGivesInvalidVersion)
{
   PositronVersionInfo info;
   info.version = ".5d4-a3-invalid";
   info.positronExe = "/tmp/nonexistent-positron-exe";

   PositronVersion version(info);
   EXPECT_FALSE(version.isValid());
}

TEST(PositronVersionTest, VersionComparisonsWork)
{
   PositronVersionInfo info;
   info.version = "2026.03.0 build 47";
   info.positronExe = "/tmp/nonexistent-positron-exe";

   PositronVersion version(info);
   EXPECT_TRUE(version.isValid());

   // Equal
   EXPECT_EQ(version, PositronVersion(2026, 3, 0, 47));

   // Less than by build
   EXPECT_LT(version, PositronVersion(2026, 3, 0, 48));
   // Less than by patch
   EXPECT_LT(version, PositronVersion(2026, 3, 1, 0));
   // Less than by month
   EXPECT_LT(version, PositronVersion(2026, 4, 0, 0));
   // Less than by year
   EXPECT_LT(version, PositronVersion(2027, 1, 0, 0));

   // Less than or equal
   EXPECT_LE(version, PositronVersion(2026, 3, 0, 47));
   EXPECT_LE(version, PositronVersion(2026, 3, 0, 48));

   // Greater than
   EXPECT_GT(version, PositronVersion(2026, 3, 0, 46));
   EXPECT_GT(version, PositronVersion(2026, 2, 0, 100));
   EXPECT_GT(version, PositronVersion(2025, 12, 0, 100));

   // Greater than or equal
   EXPECT_GE(version, PositronVersion(2026, 3, 0, 47));
   EXPECT_GE(version, PositronVersion(2025, 12, 0, 100));
}

TEST(PositronVersionTest, ToStrFormatsCorrectly)
{
   PositronVersion version(2026, 3, 0, 47);
   EXPECT_EQ(version.toStr(), "2026.03.0-47");

   PositronVersion version2(2026, 12, 1, 100);
   EXPECT_EQ(version2.toStr(), "2026.12.1-100");
}

TEST(PositronVersionTest, ExplicitInvalidVersionIsNotValid)
{
   // When version is explicitly set (not "auto"), invalid strings are fatal
   PositronVersionInfo info;
   info.version = "not-a-version";
   info.positronExe = "/tmp/nonexistent-positron-exe";

   PositronVersion version(info);
   EXPECT_FALSE(version.isValid());
}

// Helper: create a mock positron-server script that prints the given version string
core::FilePath createMockPositron(const core::FilePath& installDir,
                                  const std::string& dirName,
                                  const std::string& versionOutput)
{
   core::FilePath binDir = installDir.completeChildPath(dirName + "/bin");
   binDir.ensureDirectory();

   core::FilePath exe = binDir.completeChildPath("positron-server");
   std::string script = "#!/bin/sh\necho '" + versionOutput + "'\n";
   core::writeStringToFile(exe, script);
   exe.changeFileMode(core::FileMode::USER_READ_WRITE_EXECUTE);
   return exe;
}

TEST(PositronScanTest, EmptyDirectoryReturnsEmpty)
{
   core::FilePath tempDir;
   core::FilePath::tempFilePath("positron-scan-test", tempDir);
   tempDir.ensureDirectory();

   std::string result = scanForLatestPositronExe(tempDir.getAbsolutePath());
   EXPECT_TRUE(result.empty());

   tempDir.removeIfExists();
}

TEST(PositronScanTest, NonexistentDirectoryReturnsEmpty)
{
   std::string result = scanForLatestPositronExe("/tmp/nonexistent-positron-scan-dir-12345");
   EXPECT_TRUE(result.empty());
}

TEST(PositronScanTest, SingleInstallationIsSelected)
{
   core::FilePath tempDir;
   core::FilePath::tempFilePath("positron-scan-test", tempDir);
   tempDir.ensureDirectory();

   core::FilePath exe = createMockPositron(tempDir, "2026.03.0-96", "2026.03.0 build 96");

   std::string result = scanForLatestPositronExe(tempDir.getAbsolutePath());
   EXPECT_EQ(result, exe.getAbsolutePath());

   tempDir.removeIfExists();
}

TEST(PositronScanTest, SelectsHighestVersion)
{
   core::FilePath tempDir;
   core::FilePath::tempFilePath("positron-scan-test", tempDir);
   tempDir.ensureDirectory();

   createMockPositron(tempDir, "2026.03.0-34", "2026.03.0 build 34");
   core::FilePath newerExe = createMockPositron(tempDir, "2026.05.0-100", "2026.05.0 build 100");
   createMockPositron(tempDir, "2026.04.0-50", "2026.04.0 build 50");

   std::string result = scanForLatestPositronExe(tempDir.getAbsolutePath());
   EXPECT_EQ(result, newerExe.getAbsolutePath());

   tempDir.removeIfExists();
}

TEST(PositronScanTest, IgnoresNonDirectoryEntries)
{
   core::FilePath tempDir;
   core::FilePath::tempFilePath("positron-scan-test", tempDir);
   tempDir.ensureDirectory();

   // Create a regular file (not a directory) — should be ignored
   core::FilePath regularFile = tempDir.completeChildPath("some-file");
   core::writeStringToFile(regularFile, "not a directory");

   core::FilePath exe = createMockPositron(tempDir, "2026.03.0-96", "2026.03.0 build 96");

   std::string result = scanForLatestPositronExe(tempDir.getAbsolutePath());
   EXPECT_EQ(result, exe.getAbsolutePath());

   tempDir.removeIfExists();
}

TEST(PositronScanTest, IgnoresDirectoriesWithoutBinary)
{
   core::FilePath tempDir;
   core::FilePath::tempFilePath("positron-scan-test", tempDir);
   tempDir.ensureDirectory();

   // Directory without bin/positron-server
   core::FilePath emptySubdir = tempDir.completeChildPath("empty-dir");
   emptySubdir.ensureDirectory();

   core::FilePath exe = createMockPositron(tempDir, "2026.03.0-96", "2026.03.0 build 96");

   std::string result = scanForLatestPositronExe(tempDir.getAbsolutePath());
   EXPECT_EQ(result, exe.getAbsolutePath());

   tempDir.removeIfExists();
}

TEST(PositronScanTest, FallsBackToUnversionedCandidate)
{
   core::FilePath tempDir;
   core::FilePath::tempFilePath("positron-scan-test", tempDir);
   tempDir.ensureDirectory();

   // Create a mock that outputs an unparseable version
   core::FilePath exe = createMockPositron(tempDir, "custom", "not-a-version");

   std::string result = scanForLatestPositronExe(tempDir.getAbsolutePath());
   EXPECT_EQ(result, exe.getAbsolutePath());

   tempDir.removeIfExists();
}

} // namespace positron
} // namespace server
} // namespace rstudio
