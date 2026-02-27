/*
 * LauncherLoadBalancerTests.cpp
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
#include <gmock/gmock.h>
#include "LauncherLoadBalancer.hpp"

namespace rstudio {
namespace server {
namespace load_balancer {

TEST(LoadBalancerTest, TruncateJobOutputHandlesEmptyOutput)
{
   std::string output = "";
   int maxLogCount = 10;
   int logCount = 0;

   std::string result = truncateJobOutput(output, maxLogCount, logCount);

   // Empty output should not be truncated
   EXPECT_TRUE(result == output);
}

TEST(LoadBalancerTest, TruncateJobOutputHandlesOutputBelowLimit)
{
   std::string output = "Line 1\nLine 2\nLine 3\n";
   int maxLogCount = 10;
   int logCount = 5;

   std::string result = truncateJobOutput(output, maxLogCount, logCount);

   // Output within limits shouldn't be truncated
   EXPECT_TRUE(result == output);
}

TEST(LoadBalancerTest, TruncateJobOutputTruncatesAtCorrectPosition)
{
   std::string output = "Line 1\nLine 2\nLine 3\nLine 4\nLine 5\nLine 6\n";
   int maxLogCount = 5;
   int logCount = 3; // We already have 3 lines, can only accept 2 more

   std::string result = truncateJobOutput(output, maxLogCount, logCount);

   // Should truncate after 2 lines (since logCount + 2 = maxLogCount)
   EXPECT_TRUE(result.find("Line 1\nLine 2\n") == 0);
   EXPECT_TRUE(result.find("Line 3") == std::string::npos);
   EXPECT_TRUE(result.find("...") != std::string::npos);
   EXPECT_TRUE(result.find("Job output truncated to 5 lines") != std::string::npos);
}

TEST(LoadBalancerTest, TruncateJobOutputHandlesOutputAtExactLimit)
{
   std::string output = "Line 1\nLine 2\n";
   int maxLogCount = 10;
   int logCount = 8; // 8 lines already, 2 more max

   std::string result = truncateJobOutput(output, maxLogCount, logCount);

   // Should not truncate as we're exactly at the limit
   EXPECT_TRUE(result == output);
}

TEST(LoadBalancerTest, TruncateJobOutputHandlesLargeOutput)
{
   // Create a string with 100 lines
   std::ostringstream largeOutput;
   for (int i = 1; i <= 100; i++) {
      largeOutput << "Line " << i << "\n";
   }
   
   int maxLogCount = 20;
   int logCount = 10; // 10 lines already, 10 more max

   std::string result = truncateJobOutput(largeOutput.str(), maxLogCount, logCount);
   
   // Should truncate after 10 lines
   size_t truncateAt = 0;  // Change from int to size_t to match std::string::npos type
   for (int i = 0; i < 10; i++) {
      truncateAt = result.find("\n", truncateAt + 1);
      ASSERT_TRUE(truncateAt != std::string::npos);
   }
   
   // Should contain truncation message
   EXPECT_TRUE(result.find("...") != std::string::npos);
   EXPECT_TRUE(result.find("Job output truncated") != std::string::npos);
   
   // Line 11 should not be present
   EXPECT_TRUE(result.find("Line 11") == std::string::npos);
}

TEST(LoadBalancerTest, TruncateJobOutputHandlesOutputWithoutTrailingNewline)
{
   std::string output = "Line 1\nLine 2\nLine 3";  // No trailing newline
   int maxLogCount = 4;
   int logCount = 2; // 2 lines already, 2 more max

   std::string result = truncateJobOutput(output, maxLogCount, logCount);
   EXPECT_TRUE(result == output);
}

// --- initAuditedJobsKeyImpl tests ---

struct MockAuditedJobsConfig : IAuditedJobsConfig
{
   MOCK_METHOD(bool, isEnabled, (), (const, override));
   MOCK_METHOD(std::string, getPrivateKeyPath, (), (const, override));
};

struct MockFileReader : server_core::IFileReader
{
   MOCK_METHOD(core::Result<std::string>, readString,
      (const std::string& path), (const, override));
};

TEST(LoadBalancerTest, InitAuditedJobsKeyReturnsEmptyWhenDisabled)
{
   MockAuditedJobsConfig config;
   ON_CALL(config, isEnabled()).WillByDefault(testing::Return(false));
   MockFileReader reader;

   auto result = initAuditedJobsKeyImpl(config, reader);

   ASSERT_TRUE(result.has_value());
   EXPECT_TRUE(result.value().empty());
}

TEST(LoadBalancerTest, InitAuditedJobsKeyReturnsErrorWhenFileMissing)
{
   MockAuditedJobsConfig config;
   ON_CALL(config, isEnabled()).WillByDefault(testing::Return(true));
   ON_CALL(config, getPrivateKeyPath())
      .WillByDefault(testing::Return("/tmp/test-key"));
   MockFileReader reader;
   ON_CALL(reader, readString(testing::_))
      .WillByDefault(testing::Return(
         core::Unexpected(
            systemError(
               boost::system::errc::no_such_file_or_directory,
               ERROR_LOCATION))));

   auto result = initAuditedJobsKeyImpl(config, reader);

   EXPECT_FALSE(result.has_value());
}

TEST(LoadBalancerTest, InitAuditedJobsKeyReturnsKeyContent)
{
   std::string keyContent =
      "-----BEGIN PRIVATE KEY-----\ntest\n-----END PRIVATE KEY-----\n";
   MockAuditedJobsConfig config;
   ON_CALL(config, isEnabled()).WillByDefault(testing::Return(true));
   ON_CALL(config, getPrivateKeyPath())
      .WillByDefault(testing::Return("/tmp/test-key"));
   MockFileReader reader;
   ON_CALL(reader, readString(testing::_))
      .WillByDefault(testing::Return(keyContent));

   auto result = initAuditedJobsKeyImpl(config, reader);

   ASSERT_TRUE(result.has_value());
   EXPECT_EQ(result.value(), keyContent);
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
