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

#include <gtest/gtest.h>

#include <core/FileSerializer.hpp>

#include <shared_core/FilePath.hpp>

#include <server/ServerOptions.hpp>

#include "OutputFileStorage.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace audited_jobs {


TEST(OutputFileStorageTest, GetJobOutputFromFile)
{
   core::FilePath uri;
   core::Error error = core::FilePath::tempFilePath(uri);
   ASSERT_FALSE(error);
   error = uri.ensureDirectory();
   ASSERT_FALSE(error);

   std::string outputName = "output1";
   std::string output = "output data";
   core::writeStringToFile(uri.completePath(outputName), output);
   ASSERT_TRUE(uri.completePath(outputName).exists());

   system::User currUser;
   error = system::User::getCurrentUser(currUser);
   ASSERT_FALSE(error);
   std::string expectedOwner = currUser.getUsername();
   OutputFileStorage storage(expectedOwner);
   auto result = storage.getJobOutput(outputName, uri.getAbsolutePath());
   ASSERT_TRUE(result);
   EXPECT_EQ(result.value(), output);

   uri.remove();
}


TEST(OutputFileStorageTest, GetJobOutputFromNonExistentFile)
{
   std::string outputName = "output1";
   std::string uri = "/path/to/fake/dir";

   system::User currUser;
   core::Error error = system::User::getCurrentUser(currUser);
   ASSERT_FALSE(error);
   std::string expectedOwner = currUser.getUsername();
   OutputFileStorage storage(expectedOwner);
   auto result = storage.getJobOutput(outputName, uri);
   ASSERT_TRUE(result);
   EXPECT_EQ(result.value(), "");
}


TEST(OutputFileStorageTest, StoreJobOutputToFile)
{
   core::FilePath uri;
   core::Error error = core::FilePath::tempFilePath(uri);
   ASSERT_FALSE(error);
   error = uri.ensureDirectory();
   ASSERT_FALSE(error);

   system::User currUser;
   error = system::User::getCurrentUser(currUser);
   ASSERT_FALSE(error);
   std::string expectedOwner = currUser.getUsername();
   std::string outputName = "output1";
   std::string output = "output data";
   OutputFileStorage storage(expectedOwner);
   error = storage.storeJobOutput(outputName,
                                 uri.getAbsolutePath(),
                                 output);
   ASSERT_FALSE(error);
   ASSERT_TRUE(uri.completePath(outputName).exists());
   
   // verify the contents of the file
   std::string storedOutput;
   error = core::readStringFromFile(uri.completePath(outputName), &storedOutput);
   ASSERT_FALSE(error);
   EXPECT_EQ(storedOutput, output);

   // verify the permissions on the file
   core::FileMode fileMode;
   error = uri.completePath(outputName).getFileMode(fileMode);
   ASSERT_FALSE(error);
   EXPECT_EQ(fileMode, core::FileMode::USER_READ_WRITE);

   // verify the owner of the file
   std::string owner;
   error = uri.completePath(outputName).getFileOwner(&owner);
   ASSERT_FALSE(error);
   EXPECT_EQ(owner, expectedOwner);

   uri.remove();
}


TEST(OutputFileStorageTest, StoreJobOutputToExistingFile)
{
   core::FilePath uri;
   core::Error error = core::FilePath::tempFilePath(uri);
   ASSERT_FALSE(error);
   error = uri.ensureDirectory();
   ASSERT_FALSE(error);

   std::string outputName = "output1";
   std::string output = "output data";
   core::writeStringToFile(uri.completePath(outputName), output);
   ASSERT_TRUE(uri.completePath(outputName).exists());

   system::User currUser;
   error = system::User::getCurrentUser(currUser);
   ASSERT_FALSE(error);
   std::string expectedOwner = currUser.getUsername();
   OutputFileStorage storage(expectedOwner);
   error = storage.storeJobOutput(outputName,
                                 uri.getAbsolutePath(),
                                 output);
   ASSERT_TRUE(error);
   EXPECT_EQ(error.getCode(), boost::system::errc::file_exists);

   uri.remove();
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
