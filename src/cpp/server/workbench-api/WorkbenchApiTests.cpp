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

#include <tests/vendor/catch.hpp>
#include "WorkbenchApi.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace api {

TEST_CASE("convertJobToPwbSupervisor", "[convertJobToPwbSupervisor]") {
   std::string username = "testuser";

   SECTION("Valid job object with exe and args") {
         core::json::Object job;
         job["exe"] = "Rscript";
         job["args"] = json::toJsonArray(std::vector<std::string>{"--vanilla", "script.R"});

         auto result = convertJobToPwbSupervisor(job, username);
         REQUIRE(result);

         core::json::Object newJob = result.getValue();

         // Check if the exe is set to pwb-supervisor path
         std::string pwbSupervisorPath = getServerStringOption(kPwbSupervisorPath);
         REQUIRE(newJob["exe"].getString() == pwbSupervisorPath);

         // Check if the args are set correctly
         json::Array expectedArgs = json::toJsonArray(std::vector<std::string>{
            "--forward-environment=1",
            "--working-dir=~"
         });
         REQUIRE(newJob["args"] == expectedArgs);

         // Check if the stdin is set correctly
         REQUIRE(newJob.contains("stdin"));
         std::string stdinValue = newJob["stdin"].getString();
         REQUIRE(!stdinValue.empty());
   }

   SECTION("Job object without args") {
         core::json::Object job;
         job["exe"] = "Rscript";

         auto result = convertJobToPwbSupervisor(job, username);
         REQUIRE(result);

         core::json::Object newJob = result.getValue();

         // Check if the exe is set to pwb-supervisor path
         std::string pwbSupervisorPath = getServerStringOption(kPwbSupervisorPath);
         REQUIRE(newJob["exe"].getString() == pwbSupervisorPath);

         // Check if the args are set correctly
         json::Array expectedArgs = json::toJsonArray(std::vector<std::string>{
            "--forward-environment=1",
            "--working-dir=~"
         });
         REQUIRE(newJob["args"] == expectedArgs);

         // Check if the stdin is set correctly
         REQUIRE(newJob.contains("stdin"));
         std::string stdinValue = newJob["stdin"].getString();
         REQUIRE(!stdinValue.empty());
   }

   SECTION("Invalid job object (missing exe)") {
         core::json::Object job;

         auto result = convertJobToPwbSupervisor(job, username);
         REQUIRE_FALSE(result);
   }

   SECTION("Valid job object with isAudited true") {
      core::json::Object job;
      job["exe"] = "Rscript";
      job["args"] = json::toJsonArray(std::vector<std::string>{"--vanilla", "script.R"});

      bool isAudited = true;
      auto result = convertJobToPwbSupervisor(job, username, isAudited);
      REQUIRE(result);

      core::json::Object newJob = result.getValue();

      // Check if the exe is set to pwb-supervisor path
      std::string pwbSupervisorPath = getServerStringOption(kPwbSupervisorPath);
      REQUIRE(newJob["exe"].getString() == pwbSupervisorPath);

      // Check if the args are set correctly
      json::Array expectedArgs = json::toJsonArray(std::vector<std::string>{
         "--forward-environment=1",
         "--working-dir=~",
         "--audit-details-environment",
         "--audit-details-user-defined"
      });
      REQUIRE(newJob["args"] == expectedArgs);

      // Check if the stdin is set correctly
      REQUIRE(newJob.contains("stdin"));
      std::string stdinValue = newJob["stdin"].getString();
      REQUIRE(!stdinValue.empty());
   } 
}

}
}
}
