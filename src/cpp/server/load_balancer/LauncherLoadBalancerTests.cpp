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

#include <tests/TestThat.hpp>
#include "LauncherLoadBalancer.hpp"

namespace rstudio {
namespace server {
namespace load_balancer {

TEST_CASE("truncateJobOutput handles empty output", "[LauncherLoadBalancer]")
{
   std::string output = "";
   int maxLogCount = 10;
   int logCount = 0;

   std::string result = truncateJobOutput(output, maxLogCount, logCount);
   
   // Empty output should not be truncated
   CHECK(result == output);
}

TEST_CASE("truncateJobOutput handles output below log limit", "[LauncherLoadBalancer]")
{
   std::string output = "Line 1\nLine 2\nLine 3\n";
   int maxLogCount = 10;
   int logCount = 5;

   std::string result = truncateJobOutput(output, maxLogCount, logCount);
   
   // Output within limits shouldn't be truncated
   CHECK(result == output);
}

TEST_CASE("truncateJobOutput truncates at correct position", "[LauncherLoadBalancer]")
{
   std::string output = "Line 1\nLine 2\nLine 3\nLine 4\nLine 5\nLine 6\n";
   int maxLogCount = 5;
   int logCount = 3; // We already have 3 lines, can only accept 2 more

   std::string result = truncateJobOutput(output, maxLogCount, logCount);
   
   // Should truncate after 2 lines (since logCount + 2 = maxLogCount)
   CHECK(result.find("Line 1\nLine 2\n") == 0);
   CHECK(result.find("Line 3") == std::string::npos);
   CHECK(result.find("...") != std::string::npos);
   CHECK(result.find("Job output truncated to 5 lines") != std::string::npos);
}

TEST_CASE("truncateJobOutput handles output at exact log limit", "[LauncherLoadBalancer]")
{
   std::string output = "Line 1\nLine 2\n";
   int maxLogCount = 10;
   int logCount = 8; // 8 lines already, 2 more max

   std::string result = truncateJobOutput(output, maxLogCount, logCount);
   
   // Should not truncate as we're exactly at the limit
   CHECK(result == output);
}

TEST_CASE("truncateJobOutput handles large output", "[LauncherLoadBalancer]")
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
      REQUIRE(truncateAt != std::string::npos);
   }
   
   // Should contain truncation message
   CHECK(result.find("...") != std::string::npos);
   CHECK(result.find("Job output truncated") != std::string::npos);
   
   // Line 11 should not be present
   CHECK(result.find("Line 11") == std::string::npos);
}

TEST_CASE("truncateJobOutput handles output without trailing newline", "[LauncherLoadBalancer]")
{
   std::string output = "Line 1\nLine 2\nLine 3";  // No trailing newline
   int maxLogCount = 4;
   int logCount = 2; // 2 lines already, 2 more max

   std::string result = truncateJobOutput(output, maxLogCount, logCount);
   CHECK(result == output);
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
