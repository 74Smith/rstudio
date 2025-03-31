/*
 * JobJsonBuilderTests.cpp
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
#include <tests/vendor/catch.hpp>

#include "JobJsonBuilder.hpp"
#include "../job_launcher/Job.hpp"
#include <shared_core/json/Json.hpp>
#include <boost/make_shared.hpp>

using namespace rstudio::job_launcher::impls;
using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace audited_jobs {

TEST_CASE("jobToJsonResponse - builds JSON from Job")
{
   // Create a Job object
   auto job = boost::make_shared<Job>();
   job->id = "job123";
   job->exe = "/usr/bin/example";
   job->args = {"--flag", "value"};

   // Build JSON from Job
   JobJsonBuilderInput jobInput(job);
   core::Result<json::Object> result = jobToJsonResponse(jobInput);

   REQUIRE(result); // Ensure the result is valid

   // extract job  from JSON
   json::Object json;
   core::Error error = json::readObject(result.value(), "job", json);
   REQUIRE_FALSE(error);

   std::string id, exe;
   std::vector<std::string> args;

   error = json::readObject(json, "id", id);
   REQUIRE_FALSE(error);
   CHECK(id == "job123");

   error = json::readObject(json, "exe", exe);
   REQUIRE_FALSE(error);
   CHECK(exe == "/usr/bin/example");

   error = json::readObject(json, "args", args);
   REQUIRE_FALSE(error);
   CHECK(args.size() == 2);
   CHECK(args[0] == "--flag");
   CHECK(args[1] == "value");
}

TEST_CASE("jobToJsonResponse - builds JSON from AuditedJob")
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

   REQUIRE(result); // Ensure the result is valid

   // extract job  from JSON
   json::Object json;
   core::Error error = json::readObject(result.value(), "audited_job", json);
   REQUIRE_FALSE(error);

   std::string id, exe;
   std::vector<std::string> args;

   error = json::readObject(json, "id", id);
   REQUIRE_FALSE(error);
   CHECK(id == "audited123");

   error = json::readObject(json, "exe", exe);
   REQUIRE_FALSE(error);
   CHECK(exe == "/usr/bin/launcher");

   error = json::readObject(json, "args", args);
   REQUIRE_FALSE(error);
   CHECK(args.size() == 2);
   CHECK(args[0] == "--launcher-flag");
   CHECK(args[1] == "launcher-value");
}

TEST_CASE("jobToJsonResponse - adjusts PWB supervisor")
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

   // extract job  from JSON
   json::Object json;
   core::Error error = json::readObject(result.value(), "job", json);
   REQUIRE_FALSE(error);

   std::string id, exe;
   std::vector<std::string> args;

   error = json::readObject(json, "id", id);
   REQUIRE_FALSE(error);
   CHECK(id == "job123");

   error = json::readObject(json, "exe", exe);
   REQUIRE_FALSE(error);
   CHECK(exe == "/usr/bin/adjusted");

   error = json::readObject(json, "args", args);
   REQUIRE_FALSE(error);
   CHECK(args.size() == 2);
   CHECK(args[0] == "--adjusted-flag");
   CHECK(args[1] == "adjusted-value");
}

TEST_CASE("jobToJsonResponse - handles invalid launcherData")
{
   // Create an AuditedJob with invalid launcherData
   std::string invalidLauncherData = R"({ invalid json })";
   AuditedJob auditedJob{"audited123", AuditedJobStatus::COMPLETED, 42, "launcherJob123", invalidLauncherData};

   // Build JSON from AuditedJob
   JobJsonBuilderInput jobInput(auditedJob);
   auto result = jobToJsonResponse(jobInput);

   REQUIRE_FALSE(result); // Ensure the result is invalid
}

TEST_CASE("jobToJsonRpcResponse - wraps job in JsonRpcResponse") {
   auto job = boost::make_shared<Job>();
   job->id = "job123";
   job->exe = "/usr/bin/example";
   job->args = {"--flag", "value"};

   JobJsonBuilderInput jobInput(job);
   auto result = jobToJsonRpcResponse(jobInput);

   REQUIRE(result); // Ensure the result is valid
   json::JsonRpcResponse response = result.value();

   json::Object jobJsonResponse = response.getRawResponse();

   json::Object jobJson;
   core::Error error = json::readObject(jobJsonResponse, "job", jobJson);
   REQUIRE_FALSE(error);

   std::string id, exe;
   std::vector<std::string> args;

   error = json::readObject(jobJson, "id", id);
   REQUIRE_FALSE(error);
   CHECK(id == "job123");

   error = json::readObject(jobJson, "exe", exe);
   REQUIRE_FALSE(error);
   CHECK(exe == "/usr/bin/example");

   error = json::readObject(jobJson, "args", args);
   REQUIRE_FALSE(error);
   CHECK(args.size() == 2);
   CHECK(args[0] == "--flag");
   CHECK(args[1] == "value");
}

TEST_CASE("jobToJsonRpcResponse - wraps AuditedJob in JsonRpcResponse") {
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

   REQUIRE(result); // Ensure the result is valid
   json::JsonRpcResponse response = result.value();

   json::Object auditedJobJsonResponse = response.getRawResponse();

   json::Object auditedJobJson;
   core::Error error = json::readObject(auditedJobJsonResponse, "audited_job", auditedJobJson);
   REQUIRE_FALSE(error);

   std::string id, exe;
   std::vector<std::string> args;

   // Verify the JSON fields
   error = json::readObject(auditedJobJson, "id", id);
   REQUIRE_FALSE(error);
   CHECK(id == "audited123");

   error = json::readObject(auditedJobJson, "exe", exe);
   REQUIRE_FALSE(error);
   CHECK(exe == "/usr/bin/launcher");

   error = json::readObject(auditedJobJson, "args", args);
   REQUIRE_FALSE(error);
   CHECK(args.size() == 2);
   CHECK(args[0] == "--launcher-flag");
   CHECK(args[1] == "launcher-value");
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
