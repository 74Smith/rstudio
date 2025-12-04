/*
 * WorkbenchApiTests.hpp
 *
 * Copyright (C) 2025 by RStudio, PBC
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
#include "WorkbenchApi.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace api {

class WorkbenchApiTest : public ::testing::Test
{
protected:
   std::string username = "testuser";
};

TEST_F(WorkbenchApiTest, ValidJobObjectWithExeAndArgs) 
{
   core::json::Object job;
   job["exe"] = "Rscript";
   job["args"] = json::toJsonArray(std::vector<std::string>{"--vanilla", "script.R"});

   auto result = convertJobToPwbSupervisor(job, username);
   EXPECT_TRUE(result);

   core::json::Object newJob = result.getValue();

   // Check if the exe is set to pwb-supervisor path
   std::string pwbSupervisorPath = getServerStringOption(kPwbSupervisorPath);
   EXPECT_EQ(newJob["exe"].getString(), pwbSupervisorPath);

   // Check if the args are set correctly
   json::Array expectedArgs = json::toJsonArray(std::vector<std::string>{
      "--forward-environment=1",
      "--working-dir=~"
   });
   EXPECT_EQ(newJob["args"], expectedArgs);

   // Check if the stdin is set correctly
   EXPECT_TRUE(newJob.contains("stdin"));
   std::string stdinValue = newJob["stdin"].getString();
   EXPECT_FALSE(stdinValue.empty());
}

TEST_F(WorkbenchApiTest, JobObjectWithoutArgs) 
{
   core::json::Object job;
   job["exe"] = "Rscript";

   auto result = convertJobToPwbSupervisor(job, username);
   EXPECT_TRUE(result);

   core::json::Object newJob = result.getValue();

   // Check if the exe is set to pwb-supervisor path
   std::string pwbSupervisorPath = getServerStringOption(kPwbSupervisorPath);
   EXPECT_EQ(newJob["exe"].getString(), pwbSupervisorPath);

   // Check if the args are set correctly
   json::Array expectedArgs = json::toJsonArray(std::vector<std::string>{
      "--forward-environment=1",
      "--working-dir=~"
   });
   EXPECT_EQ(newJob["args"], expectedArgs);

   // Check if the stdin is set correctly
   EXPECT_TRUE(newJob.contains("stdin"));
   std::string stdinValue = newJob["stdin"].getString();
   EXPECT_FALSE(stdinValue.empty());
}

TEST_F(WorkbenchApiTest, InvalidJobObjectMissingExe) 
{
   core::json::Object job;

   auto result = convertJobToPwbSupervisor(job, username);
   EXPECT_FALSE(result);
}

TEST_F(WorkbenchApiTest, ValidJobObjectWithIsAuditedTrue) 
{
   core::json::Object job;
   job["exe"] = "Rscript";
   job["args"] = json::toJsonArray(std::vector<std::string>{"--vanilla", "script.R"});

   bool isAudited = true;
   auto result = convertJobToPwbSupervisor(job, username, isAudited);
   EXPECT_TRUE(result);

   core::json::Object newJob = result.getValue();

   // Check if the exe is set to pwb-supervisor path
   std::string pwbSupervisorPath = getServerStringOption(kPwbSupervisorPath);
   EXPECT_EQ(newJob["exe"].getString(), pwbSupervisorPath);

   // Check if the args are set correctly
   json::Array expectedArgs = json::toJsonArray(std::vector<std::string>{
      "--forward-environment=1",
      "--working-dir=~",
      "--audit-details-environment",
      "--audit-details-user-defined"
   });
   EXPECT_EQ(newJob["args"], expectedArgs);

   // Check if the stdin is set correctly
   EXPECT_TRUE(newJob.contains("stdin"));
   std::string stdinValue = newJob["stdin"].getString();
   EXPECT_FALSE(stdinValue.empty());
}

} // namespace api
} // namespace server
} // namespace rstudio