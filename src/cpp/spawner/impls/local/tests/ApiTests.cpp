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
#include <core/FileLogWriter.hpp>
#include <core/FileSerializer.hpp>

#include <impls/FrameworkCommunicator.hpp>
#include <spawner/Util.hpp>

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
   MemoryFrameworkCommunicator()
   {
      threads.push_back(boost::shared_ptr<boost::thread>(
                           new boost::thread(&MemoryFrameworkCommunicator::workThread, this)));
   }

   ~MemoryFrameworkCommunicator()
   {
      stopThreads();
   }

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
      stopThreads();
   }

   void workThread()
   {
      boost::asio::io_service::work work(ioService_);
      ioService_.run();
   }

   void stopThreads()
   {
      ioService_.stop();

      for (const boost::shared_ptr<boost::thread>& thread : threads)
      {
         thread->join();
      }
   }

   std::vector<PluginResponse> responses;
   std::vector<boost::shared_ptr<boost::thread> > threads;
};

namespace {

FilePath s_testDir("/tmp/local-spawner-tests");
std::string s_testUser = "kfeinauer";

void cleanupJobs()
{
   std::vector<FilePath> files;
   s_testDir.children(&files);

   for (const FilePath& file : files)
   {
      if (file.absolutePath().find(".job") == std::string::npos)
         continue;

      // delete *.job files
      file.remove();
   }
}

}

context("LocalSpawnerApiTests")
{
   test_that("init tests")
   {
      // this is not a test - just used to initialize state to begin testing
      REQUIRE_FALSE(s_testDir.ensureDirectory());
      REQUIRE_FALSE(core::system::changeFileMode(s_testDir, core::system::EveryoneReadWriteExecuteMode));

      core::system::addLogWriter(boost::shared_ptr<LogWriter>(
                                    new FileLogWriter("rstudio-local-spawner",
                                        core::system::kLogLevelDebug,
                                        s_testDir)));
      spawner::util::enableDebugLogging(true);
   }

   test_that("Can initialize")
   {
      boost::shared_ptr<IFrameworkCommunicator> comms(new MemoryFrameworkCommunicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      boost::shared_ptr<Api> api(new Api(s_testDir, true, hours(1), hours(1), comms, supervisor));
      REQUIRE_FALSE(api->init());
   }

   test_that("Can launch job and redirect output")
   {
      boost::shared_ptr<IFrameworkCommunicator> comms(new MemoryFrameworkCommunicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      boost::shared_ptr<Api> api(new Api(s_testDir, true, hours(1), hours(1), comms, supervisor));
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
      CHECK(stdoutFile.exists());

      std::string stdoutContents;
      readStringFromFile(stdoutFile, &stdoutContents, string_utils::LineEndingPosix);

      CHECK(string_utils::trimWhitespace(stdoutContents) == s_testDir.absolutePath());

      cleanupJobs();
   }

   test_that("Expired jobs are pruned")
   {
      boost::shared_ptr<IFrameworkCommunicator> comms(new MemoryFrameworkCommunicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      Job job;
      job.id = "testjob";
      job.name = "Fantastical Job";
      job.user = s_testUser;
      job.workingDirectory = "/tmp";
      job.command = "pwd";
      job.status = Job::Status::Finished;

      Job job2;
      job.id = "testjob2";
      job2.name = "Fantastical Job 2";
      job2.user = s_testUser;
      job2.command = "printenv";
      job2.status = Job::Status::Failed;

      ptime now = microsec_clock::universal_time();
      job.lastUpdateTime = now + seconds(1);
      job2.lastUpdateTime = now + seconds(4);

      std::string jobJson = json::write(job.toJson());
      std::string jobJson2 = json::write(job2.toJson());
      writeStringToFile(s_testDir.childPath("testjob.job"), jobJson, string_utils::LineEndingPosix);
      writeStringToFile(s_testDir.childPath("testjob2.job"), jobJson2, string_utils::LineEndingPosix);

      boost::shared_ptr<Api> api(new Api(s_testDir, true, seconds(2), seconds(1), comms, supervisor));
      CHECK_FALSE(api->init());

      // initial state should contain the jobs loaded from disk
      CHECK(api->numJobs() == 2);

      boost::this_thread::sleep(seconds(4));

      // after pruning, first job should go away
      CHECK(api->numJobs() == 1);

      boost::this_thread::sleep(seconds(4));

      // second pruning should remove second job
      CHECK(api->numJobs() == 0);

      // call not necessary since pruner should delete file system entries for pruned jobs
      //cleanupJobs();
   }

   test_that("Unexpired jobs are not pruned")
   {
      boost::shared_ptr<IFrameworkCommunicator> comms(new MemoryFrameworkCommunicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      Job job;
      job.id = "testjob3";
      job.name = "Fantastical Job";
      job.user = s_testUser;
      job.workingDirectory = "/tmp";
      job.command = "pwd";
      job.status = Job::Status::Finished;

      ptime now = microsec_clock::universal_time();
      job.lastUpdateTime = now + hours(1);

      std::string jobJson = json::write(job.toJson());
      writeStringToFile(s_testDir.childPath("testjob3.job"), jobJson, string_utils::LineEndingPosix);

      boost::shared_ptr<Api> api(new Api(s_testDir, true, seconds(2), seconds(1), comms, supervisor));
      CHECK_FALSE(api->init());

      // initial state should contain the job loaded from disk
      CHECK(api->numJobs() == 1);

      boost::this_thread::sleep(seconds(5));

      // job should not be pruned
      CHECK(api->numJobs() == 1);

      cleanupJobs();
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
