/*
 * ZipUtilTests.cpp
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

#include <core/ZipUtil.hpp>

#include <tests/TestThat.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <core/system/Process.hpp>
#include <boost/system/error_code.hpp>

#include <fstream>

namespace rstudio {
namespace core {
namespace zip {

TEST_CASE("compressFolder zips a single file", "[zip]")
{
   using namespace rstudio::core;

   // Create a single file with some content
   FilePath testFile;
   Error error = FilePath::tempFilePath(".txt", testFile);
   REQUIRE_FALSE(error);

   std::ofstream outFile(testFile.getAbsolutePath());
   REQUIRE(outFile.is_open());
   outFile << "This is a test file.";
   outFile.close();
   REQUIRE(testFile.exists());

   // Define the output zip file path
   FilePath zipFile = testFile.getParent().completeChildPath("test.zip");

   // Compress the single file
   error = zip::createZip(testFile, zipFile.getAbsolutePath(), false);
   REQUIRE_FALSE(error);
   REQUIRE(zipFile.exists());

   // Check if the zip file contains the expected file
   system::ProcessResult result1, result2;
   error = system::runCommand("unzip -Z1 " + zipFile.getAbsolutePath(), system::ProcessOptions(), &result1);
   REQUIRE_FALSE(error);
   REQUIRE(result1.exitStatus == 0);
   REQUIRE(result1.stdOut == (testFile.getFilename() + "\n"));

   // Unzip the archive and check that the output file has the intended contents
   error = system::runCommand("unzip -p " + zipFile.getAbsolutePath(), system::ProcessOptions(), &result2);
   REQUIRE_FALSE(error);
   REQUIRE(result2.exitStatus == 0);
   REQUIRE(result2.stdOut == "This is a test file.");

   // Clean up
   testFile.remove();
   zipFile.remove();
}

TEST_CASE("compressFolder zips a folder with nested folders and files", "[zip]")
{
   using namespace rstudio::core;

   // Create a temporary folder structure
   FilePath baseFolder;
   Error error = baseFolder.createDirectory("test_folder");
   baseFolder = baseFolder.completeChildPath("test_folder");
   REQUIRE_FALSE(error);

   error = baseFolder.createDirectory("nested");
   FilePath nestedFolder = baseFolder.completeChildPath("nested");
   REQUIRE_FALSE(error);

   FilePath file1 = baseFolder.completeChildPath("file1.txt");
   FilePath file2 = nestedFolder.completeChildPath("file2.txt");

   std::ofstream outFile1(file1.getAbsolutePath());
   REQUIRE(outFile1.is_open());
   outFile1 << "This is file1.";
   outFile1.close();
   REQUIRE(file1.exists());

   std::ofstream outFile2(file2.getAbsolutePath());
   REQUIRE(outFile2.is_open());
   outFile2 << "This is file2.";
   outFile2.close();
   REQUIRE(file2.exists());

   // Define the output zip file path
   FilePath zipFile = baseFolder.getParent().completeChildPath("test_nested.zip");

   // Compress the folder
   error = zip::createZip(baseFolder, zipFile.getAbsolutePath(), true);
   REQUIRE_FALSE(error);
   REQUIRE(zipFile.exists());

   // Check if the zip file contains the expected files
   system::ProcessResult result1, result2;
   error = system::runCommand("unzip -Z1 " + zipFile.getAbsolutePath(), system::ProcessOptions(), &result1);
   REQUIRE_FALSE(error);
   REQUIRE(result1.exitStatus == 0);
   REQUIRE(result1.stdOut.find("file1.txt") != std::string::npos);
   REQUIRE(result1.stdOut.find("nested/file2.txt") != std::string::npos);

   // Unzip the archive and check the contents of the files
   error = baseFolder.getParent().createDirectory("unzip_test");
   FilePath unzipFolder = baseFolder.getParent().completeChildPath("unzip_test");
   REQUIRE_FALSE(error);

   error = system::runCommand("unzip " + zipFile.getAbsolutePath() + " -d " + unzipFolder.getAbsolutePath(), system::ProcessOptions(), &result2);
   REQUIRE_FALSE(error);
   REQUIRE(result2.exitStatus == 0);

   FilePath unzippedFile1 = unzipFolder.completeChildPath("file1.txt");
   FilePath unzippedFile2 = unzipFolder.completeChildPath("nested/file2.txt");

   REQUIRE(unzippedFile1.exists());
   REQUIRE(unzippedFile2.exists());

   std::ifstream inFile1(unzippedFile1.getAbsolutePath());
   std::string content1((std::istreambuf_iterator<char>(inFile1)), std::istreambuf_iterator<char>());
   REQUIRE(content1 == "This is file1.");

   std::ifstream inFile2(unzippedFile2.getAbsolutePath());
   std::string content2((std::istreambuf_iterator<char>(inFile2)), std::istreambuf_iterator<char>());
   REQUIRE(content2 == "This is file2.");

   // Clean up
   baseFolder.remove();
   zipFile.remove();
   unzipFolder.remove();
}

TEST_CASE("compressFolder handles missing input file", "[zip]")
{
   using namespace rstudio::core;

   // Define a non-existent file path
   FilePath missingFile = FilePath("/nonexistent/file.txt");

   // Define the output zip file path
   FilePath zipFile = missingFile.getParent().completeChildPath("missing_test.zip");

   // Attempt to compress the non-existent file
   Error error = zip::createZip(missingFile, zipFile.getAbsolutePath(), false);

   // Verify that an appropriate error is returned
   REQUIRE(error);
   REQUIRE(error.getCode() == boost::system::errc::invalid_argument);
   REQUIRE(error.getMessage() == "Failed to create zip file for folder '/nonexistent/file.txt': /bin/sh: 1: cd: can't cd to /nonexistent\n");

   // Ensure the zip file was not created
   REQUIRE_FALSE(zipFile.exists());
}

} // namespace zip
} // namespace core
} // namespace rstudio
