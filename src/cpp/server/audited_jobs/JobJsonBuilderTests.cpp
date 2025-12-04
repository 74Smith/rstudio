/*
 * JobJsonBuilderTests.cpp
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

#include "JobJsonBuilder.hpp"
#include "../job_launcher/Job.hpp"
#include <shared_core/json/Json.hpp>
#include <boost/make_shared.hpp>

using namespace rstudio::job_launcher::impls;
using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace audited_jobs {


TEST(JobJsonBuilderTest, BuildsJsonFromJob)
{
   // Create a Job object
   auto job = boost::make_shared<Job>();
   job->id = "job123";
   job->exe = "/usr/bin/example";
   job->args = {"--flag", "value"};

   // Build JSON from Job
   JobJsonBuilderInput jobInput(job);
   core::Result<json::Object> result = jobToJsonResponse(jobInput);

   ASSERT_TRUE(result); // Ensure the result is valid

   // extract job from JSON
   json::Object json;
   core::Error error = json::readObject(result.value(), "job", json);
   ASSERT_FALSE(error);

   std::string id, exe;
   std::vector<std::string> args;

   error = json::readObject(json, "id", id);
   ASSERT_FALSE(error);
   EXPECT_EQ(id, "job123");

   error = json::readObject(json, "exe", exe);
   ASSERT_FALSE(error);
   EXPECT_EQ(exe, "/usr/bin/example");

   error = json::readObject(json, "args", args);
   ASSERT_FALSE(error);
   EXPECT_EQ(args.size(), 2U);
   EXPECT_EQ(args[0], "--flag");
   EXPECT_EQ(args[1], "value");
}


TEST(JobJsonBuilderTest, BuildsJsonFromAuditedJob)
{
   // Create an AuditedJob with launcherData
   std::string launcherData = R"({
      "id": "launcher123",
      "exe": "/usr/bin/launcher",
      "args": ["--launcher-flag", "launcher-value"],
      "stdin": ""
   })";
   AuditedJob auditedJob{"audited123", AuditedJobStatus::COMPLETED, 42, "launcherJob123", launcherData};

   // Build JSON from AuditedJob
   JobJsonBuilderInput jobInput(auditedJob);
   core::Result<json::Object> result = jobToJsonResponse(jobInput);

   ASSERT_TRUE(result); // Ensure the result is valid

   // extract job from JSON
   json::Object json;
   core::Error error = json::readObject(result.value(), "audited_job", json);
   ASSERT_FALSE(error);

   std::string id, exe;
   std::vector<std::string> args;

   error = json::readObject(json, "id", id);
   ASSERT_FALSE(error);
   EXPECT_EQ(id, "audited123");

   error = json::readObject(json, "exe", exe);
   ASSERT_FALSE(error);
   EXPECT_EQ(exe, "/usr/bin/launcher");

   error = json::readObject(json, "args", args);
   ASSERT_FALSE(error);
   EXPECT_EQ(args.size(), 2U);
   EXPECT_EQ(args[0], "--launcher-flag");
   EXPECT_EQ(args[1], "launcher-value");
}


TEST(JobJsonBuilderTest, AdjustsPwbSupervisor)
{
   // Create a Job object with PWB supervisor
   auto job = boost::make_shared<Job>();
   job->id = "job123";
   job->exe = "/usr/bin/pwb-supervisor";
   job->args = {"--flag", "value"};
   job->stdin = R"({
      "config": {
         "args": ["--adjusted-flag", "adjusted-value"]
      },
      "executablePath": "/usr/bin/adjusted"
   })";

   // Build JSON with adjustPwbSupervisor
   JobJsonBuilderInput jobInput(job);
   auto result = jobToJsonResponse(jobInput);

   // extract job from JSON
   json::Object json;
   core::Error error = json::readObject(result.value(), "job", json);
   ASSERT_FALSE(error);

   std::string id, exe;
   std::vector<std::string> args;

   error = json::readObject(json, "id", id);
   ASSERT_FALSE(error);
   EXPECT_EQ(id, "job123");

   error = json::readObject(json, "exe", exe);
   ASSERT_FALSE(error);
   EXPECT_EQ(exe, "/usr/bin/adjusted");

   error = json::readObject(json, "args", args);
   ASSERT_FALSE(error);
   EXPECT_EQ(args.size(), 2U);
   EXPECT_EQ(args[0], "--adjusted-flag");
   EXPECT_EQ(args[1], "adjusted-value");
}


TEST(JobJsonBuilderTest, HandlesInvalidLauncherData)
{
   // Create an AuditedJob with invalid launcherData
   std::string invalidLauncherData = R"({ invalid json })";
   AuditedJob auditedJob{"audited123", AuditedJobStatus::COMPLETED, 42, "launcherJob123", invalidLauncherData};

   // Build JSON from AuditedJob
   JobJsonBuilderInput jobInput(auditedJob);
   auto result = jobToJsonResponse(jobInput);

   EXPECT_FALSE(result); // Ensure the result is invalid
}


TEST(JobJsonBuilderTest, WrapsJobInJsonRpcResponse)
{
   auto job = boost::make_shared<Job>();
   job->id = "job123";
   job->exe = "/usr/bin/example";
   job->args = {"--flag", "value"};

   JobJsonBuilderInput jobInput(job);
   auto result = jobToJsonRpcResponse(jobInput);

   ASSERT_TRUE(result); // Ensure the result is valid
   json::JsonRpcResponse response = result.value();

   json::Object jobJsonResponse = response.getRawResponse();

   json::Object jobJson;
   core::Error error = json::readObject(jobJsonResponse, "job", jobJson);
   ASSERT_FALSE(error);

   std::string id, exe;
   std::vector<std::string> args;

   error = json::readObject(jobJson, "id", id);
   ASSERT_FALSE(error);
   EXPECT_EQ(id, "job123");

   error = json::readObject(jobJson, "exe", exe);
   ASSERT_FALSE(error);
   EXPECT_EQ(exe, "/usr/bin/example");

   error = json::readObject(jobJson, "args", args);
   ASSERT_FALSE(error);
   EXPECT_EQ(args.size(), 2U);
   EXPECT_EQ(args[0], "--flag");
   EXPECT_EQ(args[1], "value");
}


TEST(JobJsonBuilderTest, WrapsAuditedJobInJsonRpcResponse)
{
   // Create an AuditedJob with launcherData
   std::string launcherData = R"({
      "id": "launcher123",
      "exe": "/usr/bin/launcher",
      "args": ["--launcher-flag", "launcher-value"],
      "stdin": ""
   })";
   AuditedJob auditedJob{"audited123", AuditedJobStatus::COMPLETED, 42, "launcherJob123", launcherData};

   // Build JSON-RPC response from AuditedJob
   JobJsonBuilderInput jobInput(auditedJob);
   auto result = jobToJsonRpcResponse(jobInput);

   ASSERT_TRUE(result); // Ensure the result is valid
   json::JsonRpcResponse response = result.value();

   json::Object auditedJobJsonResponse = response.getRawResponse();

   json::Object auditedJobJson;
   core::Error error = json::readObject(auditedJobJsonResponse, "audited_job", auditedJobJson);
   ASSERT_FALSE(error);

   std::string id, exe;
   std::vector<std::string> args;

   // Verify the JSON fields
   error = json::readObject(auditedJobJson, "id", id);
   ASSERT_FALSE(error);
   EXPECT_EQ(id, "audited123");

   error = json::readObject(auditedJobJson, "exe", exe);
   ASSERT_FALSE(error);
   EXPECT_EQ(exe, "/usr/bin/launcher");

   error = json::readObject(auditedJobJson, "args", args);
   ASSERT_FALSE(error);
   EXPECT_EQ(args.size(), 2U);
   EXPECT_EQ(args[0], "--launcher-flag");
   EXPECT_EQ(args[1], "launcher-value");
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
