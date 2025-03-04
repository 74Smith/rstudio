/*
 * OutputFileStorageTests.cpp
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

#include <core/FileSerializer.hpp>

#include <shared_core/FilePath.hpp>

#include <server/ServerOptions.hpp>

#include <tests/TestThat.hpp>

#include "OutputFileStorage.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace audited_jobs {

test_context("Audited Job Output File Storage Tests")
{
   test_that("Get job output from file")
   {
      core::FilePath uri;
      core::Error error = core::FilePath::tempFilePath(uri);
      expect_false(error);
      error = uri.ensureDirectory();
      expect_false(error);

      std::string outputName = "output1";
      std::string output = "output data";
      core::writeStringToFile(uri.completePath(outputName), output);
      expect_true(uri.completePath(outputName).exists());

      system::User currUser;
      error = system::User::getCurrentUser(currUser);
      expect_false(error);
      std::string expectedOwner = currUser.getUsername();
      std::string jobId = "job1";
      OutputFileStorage storage(expectedOwner);
      auto result = storage.getJobOutput(jobId, outputName, uri.getAbsolutePath());
      expect_true(result);
      expect_equal(result.value(), output);

      uri.remove();
   }

   test_that("Get job output from non-existent file")
   {
      std::string jobId = "job1";
      std::string outputName = "output1";
      std::string uri = "/path/to/fake/dir";

      system::User currUser;
      core::Error error = system::User::getCurrentUser(currUser);
      expect_false(error);
      std::string expectedOwner = currUser.getUsername();
      OutputFileStorage storage(expectedOwner);
      auto result = storage.getJobOutput(jobId, outputName, uri);
      expect_false(result);
      expect_equal(result.error().getCode(), boost::system::errc::no_such_file_or_directory);
   }

   test_that("Store job output to file")
   {
      core::FilePath uri;
      core::Error error = core::FilePath::tempFilePath(uri);
      expect_false(error);
      error = uri.ensureDirectory();
      expect_false(error);

      system::User currUser;
      error = system::User::getCurrentUser(currUser);
      expect_false(error);
      std::string expectedOwner = currUser.getUsername();
      std::string jobId = "job1";
      std::string outputName = "output1";
      std::string output = "output data";
      OutputFileStorage storage(expectedOwner);
      error = storage.storeJobOutput(jobId,
                                     outputName,
                                     uri.getAbsolutePath(),
                                     output);
      expect_false(error);
      expect_true(uri.completePath(outputName).exists());
      
      // verify the contents of the file
      std::string storedOutput;
      error = core::readStringFromFile(uri.completePath(outputName), &storedOutput);
      expect_false(error);
      expect_equal(storedOutput, output);

      // verify the permissions on the file
      core::FileMode fileMode;
      error = uri.completePath(outputName).getFileMode(fileMode);
      expect_false(error);
      expect_equal(fileMode, core::FileMode::USER_READ_WRITE);

      // verify the owner of the file
      std::string owner;
      error = uri.completePath(outputName).getFileOwner(&owner);
      expect_false(error);
      expect_false(error);
      expect_equal(owner, expectedOwner);

      uri.remove();
   }

   test_that("Store job output to existing file")
   {
      core::FilePath uri;
      core::Error error = core::FilePath::tempFilePath(uri);
      expect_false(error);
      error = uri.ensureDirectory();
      expect_false(error);

      std::string outputName = "output1";
      std::string output = "output data";
      core::writeStringToFile(uri.completePath(outputName), output);
      expect_true(uri.completePath(outputName).exists());

      system::User currUser;
      error = system::User::getCurrentUser(currUser);
      expect_false(error);
      std::string expectedOwner = currUser.getUsername();
      std::string jobId = "job1";
      OutputFileStorage storage(expectedOwner);
      error = storage.storeJobOutput(jobId,
                                     outputName,
                                     uri.getAbsolutePath(),
                                     output);
      expect_true(error);
      expect_equal(error.getCode(), boost::system::errc::file_exists);

      uri.remove();
   }
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
