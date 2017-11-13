/*
 * ApiTests.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#include <core/system/FileMode.hpp>
#include <core/FileSerializer.hpp>

#include <impls/FrameworkCommunicator.hpp>

#include <tests/TestThat.hpp>

#include "../Api.hpp"

using namespace rstudio::core;
using namespace boost::posix_time;

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

struct MemoryFrameworkCommunicator : IFrameworkCommunicator
{
   void registerRequestHandler(RequestHandler handler)
   {
   }

   void sendResponse(const PluginResponse& response)
   {
   }

   Error start()
   {
      return Success();
   }

   void stop()
   {
   }

   std::vector<PluginResponse> responses;
};

context("LocalSpawnerApiTests")
{
   FilePath s_testDir("/tmp/local-spawner-tests");
   std::string s_testUser = "kfeinauer";

   test_that("init tests")
   {
      // this is not a test - just used to initialize state to begin testing
      REQUIRE_FALSE(s_testDir.ensureDirectory());
      REQUIRE_FALSE(core::system::changeFileMode(s_testDir, core::system::EveryoneReadWriteExecuteMode));
   }

   test_that("Can initialize")
   {
      boost::shared_ptr<IFrameworkCommunicator> comms(new MemoryFrameworkCommunicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      boost::shared_ptr<Api> api(new Api(s_testDir, hours(1), hours(1), comms, supervisor));
      REQUIRE_FALSE(api->init());
   }

   test_that("Can launch job and redirect output")
   {
      boost::shared_ptr<IFrameworkCommunicator> comms(new MemoryFrameworkCommunicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      boost::shared_ptr<Api> api(new Api(s_testDir, hours(1), hours(1), comms, supervisor));
      REQUIRE_FALSE(api->init());

      Job job;
      job.name = "Test Job";
      job.user = s_testUser;
      job.workingDirectory = s_testDir.absolutePath();
      job.command = "pwd";

      FilePath stdoutFile = s_testDir.childPath("test.out");
      job.stdoutFile = stdoutFile.absolutePath();

      boost::shared_ptr<SubmitJobRequest> jobRequest(new SubmitJobRequest(1, s_testUser, job.toJson()));
      jobRequest->job = job.toJson();

      api->submitJob(jobRequest);

      boost::this_thread::sleep(seconds(1));

      // check to make sure the stdout file exists and contains the expected output
      REQUIRE(stdoutFile.exists());

      std::string stdoutContents;
      readStringFromFile(stdoutFile, &stdoutContents, string_utils::LineEndingPosix);

      REQUIRE(string_utils::trimWhitespace(stdoutContents) == s_testDir.absolutePath());
   }

   test_that("cleanup tests")
   {
      // this is not a test - just used to cleanup state used while testing
      REQUIRE_FALSE(s_testDir.removeIfExists());
   }
}

} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio
