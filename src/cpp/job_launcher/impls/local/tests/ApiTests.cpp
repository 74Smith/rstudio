/*
 * ApiTests.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#include <numeric>

#include <core/DateTime.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/PosixSystem.hpp>

#include <shared_core/FileLogDestination.hpp>
#include <shared_core/Logger.hpp>

#include <impls/FrameworkCommunicator.hpp>
#include <impls/ProcessSpawning.hpp>

#include <launcher/Util.hpp>

#include <tests/TestThat.hpp>

#include "../Api.hpp"

using namespace rstudio::core;
using namespace boost::posix_time;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

struct MemoryFrameworkCommunicator : IFrameworkCommunicator
{
   MemoryFrameworkCommunicator()
   {
      // NOTE - we currently perform assertions in callback threads
      // Catch2 assertions are currently NOT thread safe, so this causes us to crash sometimes
      //
      // Because of this, we should ONLY start one thread here to greatly reduce our odds of
      // crashing due to multithreaded access to assertion macros
      for (int i = 0; i < 1; ++i)
      {
         threads.push_back(boost::shared_ptr<boost::thread>(
                              new boost::thread(&MemoryFrameworkCommunicator::workThread, this)));
      }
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
      if (onResponse)
         onResponse(response);
   }

   Error start()
   {
      return Success();
   }

   void stop()
   {
      stopThreads();
   }

   void waitForExit()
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
         // lazy check to make sure we don't attempt to join ourselves
         // this is possible because callbacks in the Api can keep this object alive
         // and therefore can be responsible for destroying the MemoryCommunicator on a threadpool thread
         if (thread->get_id() != boost::this_thread::get_id())
            thread->join();
      }
   }

   boost::function<void(const PluginResponse&)> onResponse;
   std::vector<boost::shared_ptr<boost::thread> > threads;
};

namespace {

FilePath s_testDir("/tmp/local-launcher-tests");
FilePath s_jobsDir("/tmp/local-launcher-tests/jobs/localhost");
FilePath s_outputDir("/tmp/local-launcher-tests/output");

std::string s_testUser;
std::string s_testUser2;

void cleanupJobs()
{
   std::vector<FilePath> files;
   s_jobsDir.getChildren(files);

   for (const FilePath& file : files)
   {
      if (file.getAbsolutePath().find(".job") == std::string::npos)
         continue;

      // delete *.job files
      file.remove();
   }
}

void checkJobSize(const PluginResponse& response, int size)
{
   CHECK(response.messageType() == ResponseType::JobStateResponse);

   if (response.messageType() != ResponseType::JobStateResponse)
      return;

   const JobStateResponse& jobState = dynamic_cast<const JobStateResponse&>(response);
   const json::Array& jobArray = jobState.jobsJson;

   CHECK(jobArray.getSize() == size);
}

void checkJobStatus(const PluginResponse& response, const std::string& jobId, const char* jobStatus)
{
   CHECK(response.messageType() == ResponseType::JobStateResponse);

   if (response.messageType() != ResponseType::JobStateResponse)
      return;

   const JobStateResponse& jobState = dynamic_cast<const JobStateResponse&>(response);
   const json::Array& jobArray = jobState.jobsJson;

   CHECK(jobArray.getSize() == 1);

   JobPtr job;
   Error error = Job::fromJson(jobArray.getValueAt(0).getObject(), &job);
   CHECK_FALSE(error);

   CHECK(jobId == jobId);
   CHECK(job->status == jobStatus);
}

void checkSuccessfulControlOperation(const PluginResponse& response)
{
   CHECK(response.messageType() == ResponseType::JobControlResponse);

   if (response.messageType() != ResponseType::JobControlResponse)
      return;

   const JobControlResponse& controlResponse = dynamic_cast<const JobControlResponse&>(response);

   bool completed = false;
   Error error = json::readObject(response.data, "operationComplete", completed);
   CHECK_FALSE(error);

   CHECK(completed);
}

}

test_context("LocalLauncherApiTests")
{
   test_that("init tests")
   {
      // this is not a test - just used to initialize state to begin testing
      // ensure the test is run with root privilege - this is necessary because
      // we test the entire functionality of the local launcher, which needs root privilege
      // to spawn processes as another user (and rsandbox requires root)
      bool isRoot = core::system::effectiveUserIsRoot();
      CHECK(isRoot);
      if (!isRoot)
         ::_exit(1);

      s_testUser = "root";

      // create a second test user
      core::system::ProcessResult result;
      core::system::ProcessOptions options;
      options.threadSafe = true;
      REQUIRE_FALSE(core::system::runCommand("useradd local-launcher-test-user",
                                             options, &result));
      s_testUser2 = "local-launcher-test-user";

      // create a directory to store data for the tests
      REQUIRE_FALSE(s_testDir.ensureDirectory());
      REQUIRE_FALSE(s_testDir.changeFileMode(core::FileMode::ALL_READ_WRITE_EXECUTE));

      // set path of rsandbox to point to the locally built rsandbox (if we can find it)
      FilePath executablePath;
      core::Error error = core::system::executablePath("", &executablePath);
      if (!error)
      {
         // expected test directory layout:
         // server/sandbox/rsandbox
         // job_launcher/impls/local/local-launcher-tests
         FilePath rsandboxPath = executablePath.getParent().getParent().getParent().getParent().completePath("server/sandbox/rsandbox");
         if (rsandboxPath.exists())
            process_spawning::setRsandboxPath(rsandboxPath.getAbsolutePath());
         else
            std::cerr << "rsandbox path cannot be determined - using default path" << std::endl;
      }
      else
         std::cerr << "Test executable path cannot be determined - using default rsandbox path" << std::endl;

      // set process spawning to use unprivileged mode (as we are likely running within a docker container)
      process_spawning::setUnprivilegedMode(true);

      // enable diagnostic logging
      core::log::setProgramId("rstudio-local-launcher");
      core::log::addLogDestination(std::shared_ptr<core::log::ILogDestination>(
         new core::log::FileLogDestination(core::system::generateShortenedUuid(),
                                           core::log::LogLevel::DEBUG,
                                           core::log::LogMessageFormatType::PRETTY,
                                           "rstudio-local-launcher",
                                           s_testDir)));
   }

   test_that("Can initialize")
   {
      boost::shared_ptr<IFrameworkCommunicator> comms(new MemoryFrameworkCommunicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      boost::shared_ptr<Api> api(new Api("local", "localhost", s_testDir, true, hours(1), hours(1), comms, supervisor));
      REQUIRE_FALSE(api->init());
   }

   test_that("Can launch job and redirect output")
   {
      boost::shared_ptr<IFrameworkCommunicator> comms(new MemoryFrameworkCommunicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      boost::shared_ptr<Api> api(new Api("local", "localhost", s_testDir, true, hours(1), hours(1), comms, supervisor));
      REQUIRE_FALSE(api->init());

      Job job;
      job.name = "Test Job";
      job.user = s_testUser;
      job.workingDirectory = s_testDir.getAbsolutePath();
      job.command = "pwd";

      FilePath stdoutFile = s_testDir.completeChildPath("test.out");
      job.stdoutFile = stdoutFile.getAbsolutePath();

      boost::shared_ptr<SubmitJobRequest> jobRequest(new SubmitJobRequest(1, s_testUser, s_testUser, job.toJson()));

      api->handleSubmitJob(jobRequest);

      boost::this_thread::sleep(seconds(1));

      // check to make sure the stdout file exists and contains the expected output
      CHECK(stdoutFile.exists());

      std::string stdoutContents;
      readStringFromFile(stdoutFile, &stdoutContents, string_utils::LineEndingPosix);

      CHECK(string_utils::trimWhitespace(stdoutContents) == s_testDir.getAbsolutePath());

      comms->waitForExit();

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

      std::string jobJson = job.toJson().write();
      std::string jobJson2 = job2.toJson().write();
      writeStringToFile(s_jobsDir.completeChildPath("testjob.job"), jobJson, string_utils::LineEndingPosix);
      writeStringToFile(s_jobsDir.completeChildPath("testjob2.job"), jobJson2, string_utils::LineEndingPosix);

      boost::shared_ptr<Api> api(new Api("local", "localhost", s_testDir, true, seconds(1), seconds(1), comms, supervisor));
      CHECK_FALSE(api->init());

      // initial state should contain the jobs loaded from disk
      CHECK(api->numJobs() == 2);

      boost::this_thread::sleep(seconds(4));

      // after pruning, first job should go away
      CHECK(api->numJobs() == 1);

      boost::this_thread::sleep(seconds(4));

      // second pruning should remove second job
      CHECK(api->numJobs() == 0);

      comms->waitForExit();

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

      std::string jobJson = job.toJson().write();
      writeStringToFile(s_jobsDir.completeChildPath("testjob3.job"), jobJson, string_utils::LineEndingPosix);

      boost::shared_ptr<Api> api(new Api("local", "localhost", s_testDir, true, seconds(2), seconds(1), comms, supervisor));
      CHECK_FALSE(api->init());

      // initial state should contain the job loaded from disk
      CHECK(api->numJobs() == 1);

      boost::this_thread::sleep(seconds(5));

      // job should not be pruned
      CHECK(api->numJobs() == 1);

      comms->waitForExit();

      cleanupJobs();
   }

   test_that("Can get job state for single job")
   {
      MemoryFrameworkCommunicator* communicator = new MemoryFrameworkCommunicator();
      boost::shared_ptr<IFrameworkCommunicator> comms(communicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      boost::shared_ptr<Api> api(new Api("local", "localhost", s_testDir, true, hours(1), hours(1), comms, supervisor));
      REQUIRE_FALSE(api->init());

      Job job;
      job.name = "Test Job";
      job.user = s_testUser;
      job.workingDirectory = s_testDir.getAbsolutePath();
      job.command = "pwd";

      FilePath stdoutFile = s_testDir.completeChildPath("test.out");
      job.stdoutFile = stdoutFile.getAbsolutePath();

      boost::shared_ptr<SubmitJobRequest> jobRequest(new SubmitJobRequest(1, s_testUser, s_testUser, job.toJson()));

      // set up callback to retrieve the job id from the returned newly created job
      std::string jobId;
      communicator->onResponse = [&](const PluginResponse& response)
      {
         CHECK(response.messageType() == ResponseType::JobStateResponse);

         if (response.messageType() != ResponseType::JobStateResponse)
            return;

         const JobStateResponse& jobState = dynamic_cast<const JobStateResponse&>(response);
         const json::Array& jobArray = jobState.jobsJson;

         CHECK(jobArray.getSize() == 1);

         JobPtr job;
         Error error = Job::fromJson(jobArray.getValueAt(0).getObject(), &job);
         CHECK_FALSE(error);

         CHECK(job->status == Job::Status::Pending);

         jobId = job->id;
      };

      // submit job - this will populate the id via callback specified above
      api->handleSubmitJob(jobRequest);

      // ensure process has time to exit
      boost::this_thread::sleep(seconds(2));

      // create new callback to ensure the job is retrieved
      communicator->onResponse = [&](const PluginResponse& response)
      {
         CHECK(response.messageType() == ResponseType::JobStateResponse);

         if (response.messageType() != ResponseType::JobStateResponse)
            return;

         const JobStateResponse& jobState = dynamic_cast<const JobStateResponse&>(response);
         const json::Array& jobArray = jobState.jobsJson;

         CHECK(jobArray.getSize() == 1);

         JobPtr job;
         Error error = Job::fromJson(jobArray.getValueAt(0).getObject(), &job);
         CHECK_FALSE(error);

         CHECK(jobId == job->id);
         CHECK(job->exitCode.get() == 0);
         CHECK(job->status == impls::Job::Status::Finished);
      };

      // query for the job specified by the returned job id
      boost::shared_ptr<JobStateRequest> jobStateRequest(
               new JobStateRequest(1, s_testUser, s_testUser, "ENCODED-JOB-ID", jobId));
      api->handleGetJobState(jobStateRequest);

      comms->waitForExit();

      cleanupJobs();
   }

   test_that("Can get job state for all jobs")
   {
      MemoryFrameworkCommunicator* communicator = new MemoryFrameworkCommunicator();
      boost::shared_ptr<IFrameworkCommunicator> comms(communicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      boost::shared_ptr<Api> api(new Api("local", "localhost", s_testDir, true, hours(1), hours(1), comms, supervisor));
      REQUIRE_FALSE(api->init());

      Job job;
      job.name = "Test Job";
      job.user = s_testUser;
      job.workingDirectory = s_testDir.getAbsolutePath();
      job.command = "pwd";

      Job job2;
      job2.name = "Test Job 2";
      job2.user = s_testUser;
      job2.command = "pwd";

      Job job3;
      job3.name = "Another job";
      job3.user = s_testUser2;
      job3.command = "echo";
      job3.args = {"hello"};

      // submit jobs
      boost::shared_ptr<SubmitJobRequest> jobRequest(
               new SubmitJobRequest(1, s_testUser, s_testUser, job.toJson()));
      boost::shared_ptr<SubmitJobRequest> jobRequest2(
               new SubmitJobRequest(2, s_testUser, s_testUser, job2.toJson()));
      boost::shared_ptr<SubmitJobRequest> jobRequest3(
               new SubmitJobRequest(3, s_testUser, s_testUser2, job3.toJson()));
      api->handleSubmitJob(jobRequest);
      api->handleSubmitJob(jobRequest2);
      api->handleSubmitJob(jobRequest3);

      // ensure processes have time to exit
      boost::this_thread::sleep(seconds(2));

      // create new callback to ensure 2 jobs are retrieved for the s_testUser case
      communicator->onResponse = [&](const PluginResponse& response)
      {
         checkJobSize(response, 2);
      };

      // query for the all jobs for s_testUser
      boost::shared_ptr<JobStateRequest> jobStateRequest2(
               new JobStateRequest(4, s_testUser, s_testUser, "*", "*"));
      api->handleGetJobState(jobStateRequest2);

      // query for all jobs for all users
      communicator->onResponse = [&](const PluginResponse& response)
      {
         checkJobSize(response, 3);
      };
      boost::shared_ptr<JobStateRequest> jobStateRequest(new JobStateRequest(5, "*", "*", "*", "*"));
      api->handleGetJobState(jobStateRequest);

      comms->waitForExit();

      cleanupJobs();
   }

   test_that("Can get job states within date range")
   {
      MemoryFrameworkCommunicator* communicator = new MemoryFrameworkCommunicator();
      boost::shared_ptr<IFrameworkCommunicator> comms(communicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      ptime now = microsec_clock::universal_time();

      // construct old jobs
      Job job;
      job.id = "testjob4";
      job.name = "The Fourth Job";
      job.user = s_testUser;
      job.command = "pwd";
      job.submissionTime = now - minutes(30);
      job.lastUpdateTime =  now - minutes(28);
      job.status = Job::Status::Finished;

      Job job2;
      job2.id = "testjob5";
      job2.name = "The Fifth Job";
      job2.user = s_testUser;
      job2.command = "pwd";
      job2.submissionTime = microsec_clock::universal_time() - minutes(5);
      job2.lastUpdateTime =  microsec_clock::universal_time() - minutes(4);
      job2.status = Job::Status::Finished;

      // save them to file
      std::string jobJson = job.toJson().write();
      writeStringToFile(s_jobsDir.completeChildPath("testjob4.job"), jobJson, string_utils::LineEndingPosix);
      std::string jobJson2 = job2.toJson().write();
      writeStringToFile(s_jobsDir.completeChildPath("testjob5.job"), jobJson2, string_utils::LineEndingPosix);

      // initialize Api
      boost::shared_ptr<Api> api(new Api("local", "localhost", s_testDir, true, hours(24), hours(1), comms, supervisor));
      CHECK_FALSE(api->init());

      // initial state should contain the jobs loaded from disk
      CHECK(api->numJobs() == 2);

      // attempt to get jobs within a date range too far in the past - should return 0 jobs
      communicator->onResponse = [&](const PluginResponse& response)
      {
         checkJobSize(response, 0);
      };
      std::string startTime = date_time::format(now - hours(24), "%Y-%m-%dT%H:%M:%S%F");
      std::string endTime = date_time::format(now - minutes(40), "%Y-%m-%dT%H:%M:%S%F");
      boost::shared_ptr<JobStateRequest> jobStateRequest(new JobStateRequest(1, s_testUser, s_testUser,
                                                                             "*", "*",
                                                                             boost::none, boost::none,
                                                                             startTime, endTime));
      api->handleGetJobState(jobStateRequest);

      // attempt to get jobs that should only include the oldest of the two
      communicator->onResponse = [&](const PluginResponse& response)
      {
         checkJobSize(response, 1);
      };
      startTime = date_time::format(now - hours(24), "%Y-%m-%dT%H:%M:%S%F");
      endTime = date_time::format(now - minutes(25), "%Y-%m-%dT%H:%M:%S%F");
      boost::shared_ptr<JobStateRequest> jobStateRequest2(new JobStateRequest(2, s_testUser, s_testUser,
                                                                              "*", "*",
                                                                              boost::none, boost::none,
                                                                              startTime, endTime));
      api->handleGetJobState(jobStateRequest2);

      // attempt to get jobs that should include both jobs
      communicator->onResponse = [&](const PluginResponse& response)
      {
         checkJobSize(response, 2);
      };

      endTime = date_time::format(now, "%Y-%m-%dT%H:%M:%S%F");
      boost::shared_ptr<JobStateRequest> jobStateRequest3(new JobStateRequest(3, s_testUser, s_testUser,
                                                                              "*", "*",
                                                                              boost::none, boost::none,
                                                                              boost::none, endTime));
      api->handleGetJobState(jobStateRequest3);

      // attempt to get jobs that should only include the newest job
      communicator->onResponse = [&](const PluginResponse& response)
      {
         checkJobSize(response, 1);
      };
      startTime = date_time::format(now - minutes(10), "%Y-%m-%dT%H:%M:%S%F");
      endTime = date_time::format(now - minutes(3), "%Y-%m-%dT%H:%M:%S%F");
      boost::shared_ptr<JobStateRequest> jobStateRequest4(new JobStateRequest(1, s_testUser, s_testUser,
                                                                              "*", "*",
                                                                              boost::none, boost::none,
                                                                              startTime, endTime));
      api->handleGetJobState(jobStateRequest4);

      comms->waitForExit();

      cleanupJobs();
   }

   test_that("can get resource utilization streams for jobs")
   {
      MemoryFrameworkCommunicator* communicator = new MemoryFrameworkCommunicator();
      boost::shared_ptr<IFrameworkCommunicator> comms(communicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      boost::shared_ptr<Api> api(new Api("local", "localhost", s_testDir, true, hours(1), hours(1), comms, supervisor));
      REQUIRE_FALSE(api->init());

      Job job;
      job.name = "Resource Job 1";
      job.user = s_testUser;
      job.command = "python -c \"import time\nstart = time.time()\nwhile time.time() - start < 10:\n   i=5+5\"";

      Job job2;
      job2.name = "Resource Job 1";
      job2.user = s_testUser;
      job2.command = "python -c \"import time\nstart = time.time()\nwhile time.time() - start < 10:\n   i=100^3\n   time.sleep(1)\"";

      std::string jobId1;
      std::string jobId2;

      boost::mutex mutex;
      boost::condition_variable cond;
      int runningJobs = 0;

      communicator->onResponse = [&](const PluginResponse& response)
      {
         CHECK((response.messageType() == ResponseType::JobStateResponse ||
                response.messageType() == ResponseType::JobStatusResponse));

         if (response.messageType() == ResponseType::JobStateResponse)
         {
            const JobStateResponse& jsResponse = dynamic_cast<const JobStateResponse&>(response);

            JobPtr job;
            Error error = Job::fromJson(jsResponse.jobsJson.getValueAt(0).getObject(), &job);
            CHECK_FALSE(error);

            if (jobId1.empty())
               jobId1 = job->id;
            else
               jobId2 = job->id;
         }
         else if (response.messageType() == ResponseType::JobStatusResponse)
         {
            std::string status;
            CHECK_FALSE(json::readObject(response.data, "status", status));

            // wait for job to start running
            if (status == Job::Status::Running)
            {
               boost::unique_lock<boost::mutex> lock(mutex);
               runningJobs++;
               if (runningJobs == 2)
                  cond.notify_all();
            }
         }
      };

      // stream job status
      boost::shared_ptr<JobStatusRequest> statusRequest(
               new JobStatusRequest(1, s_testUser, s_testUser, "*", "*"));
      api->handleGetJobStatus(statusRequest);

      // submit jobs / populate job ids
      boost::shared_ptr<SubmitJobRequest> jobRequest(
               new SubmitJobRequest(2, s_testUser, s_testUser, job.toJson()));
      boost::shared_ptr<SubmitJobRequest> jobRequest2(
               new SubmitJobRequest(3, s_testUser, s_testUser, job2.toJson()));
      api->handleSubmitJob(jobRequest);
      api->handleSubmitJob(jobRequest2);

      // wait for jobs to start
      boost::unique_lock<boost::mutex> lock(mutex);
      if (runningJobs != 2)
      {
         bool timedOut = !cond.timed_wait(lock, seconds(5), [&]{return runningJobs == 2;});
         CHECK(!timedOut);
         CHECK(runningJobs == 2);
      }

      // cancel job status request
      boost::shared_ptr<JobStatusRequest> cancelStatusRequest(
               new JobStatusRequest(1, s_testUser, s_testUser, "*", "*", true));
      api->handleGetJobStatus(cancelStatusRequest);

      // open three job resource util streams - 2 for the first request, 1 for the second
      std::vector<double> cpuPercents1;
      std::vector<double> cpuPercents2;
      bool stream1Complete = false;
      bool stream2Complete = false;
      bool streamsComplete = false;

      communicator->onResponse = [&](const PluginResponse& response)
      {
         CHECK(response.messageType() == ResponseType::JobResourceUtilizationResponse);

         if (response.messageType() != ResponseType::JobResourceUtilizationResponse)
         {
            std::cout << response.data.write() << std::endl;
            return;
         }

         const JobResourceUtilizationResponse& resourceResponse = dynamic_cast<const JobResourceUtilizationResponse&>(response);

         CHECK((resourceResponse.sequences.size() == 1 || resourceResponse.sequences.size() == 2));

         boost::unique_lock<boost::mutex> lock(mutex);

         if (resourceResponse.sequences.size() == 1)
         {
            CHECK(resourceResponse.sequences.at(0).requestId == 6);

            CHECK_FALSE(json::readObject(resourceResponse.data, "complete", stream2Complete));
            if (!stream2Complete)
            {
               double cpuPercent;
               CHECK_FALSE(json::readObject(resourceResponse.data, "cpuPercent", cpuPercent));
               cpuPercents2.push_back(cpuPercent);
            }
         }
         else
         {
            int reqId1 = resourceResponse.sequences.at(0).requestId;
            int reqId2 = resourceResponse.sequences.at(1).requestId;

            CHECK((reqId1 == 4 || reqId1 == 5));
            CHECK((reqId2 == 4 || reqId2 == 5));
            CHECK(reqId1 != reqId2);

            CHECK_FALSE(json::readObject(resourceResponse.data, "complete", stream1Complete));
            if (!stream1Complete)
            {
               double cpuPercent;
               CHECK_FALSE(json::readObject(resourceResponse.data, "cpuPercent", cpuPercent));
               cpuPercents1.push_back(cpuPercent);
            }
         }

         if (stream1Complete && stream2Complete)
         {
            streamsComplete = true;
            cond.notify_all();
         }
      };

      boost::shared_ptr<JobResourceUtilizationRequest> resourceRequest(
               new JobResourceUtilizationRequest(4, s_testUser, s_testUser, "ENCODED-JOB-ID", jobId1));
      boost::shared_ptr<JobResourceUtilizationRequest> resourceRequest2(
               new JobResourceUtilizationRequest(5, "*", "*", "ENCODED-JOB-ID", jobId1));
      boost::shared_ptr<JobResourceUtilizationRequest> resourceRequest3(
               new JobResourceUtilizationRequest(6, s_testUser, s_testUser, "ENCODED-JOB-ID2", jobId2));

      api->handleGetJobResourceUtilization(resourceRequest);
      api->handleGetJobResourceUtilization(resourceRequest2);
      api->handleGetJobResourceUtilization(resourceRequest3);

      bool timedOut = !cond.timed_wait<seconds>(lock, seconds(20), [&]{return streamsComplete;});

      CHECK(!timedOut);
      CHECK(streamsComplete);

      // compare resource utilization values
      // on average, job2 should be significantly lower
      double average1 = std::accumulate(cpuPercents1.begin(), cpuPercents1.end(), 0) /
            (double)cpuPercents1.size();
      double average2 = std::accumulate(cpuPercents2.begin(), cpuPercents2.end(), 0) /
            (double)cpuPercents2.size();

      CHECK(average1 > average2 * 2.0);

      comms->waitForExit();

      cleanupJobs();
   }

   test_that("Can get output streams for job")
   {
      MemoryFrameworkCommunicator* communicator = new MemoryFrameworkCommunicator();
      boost::shared_ptr<IFrameworkCommunicator> comms(communicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      boost::shared_ptr<Api> api(new Api("local", "localhost", s_testDir, true, hours(1), hours(1), comms, supervisor));
      REQUIRE_FALSE(api->init());

      Job job;
      job.name = "Output Job";
      job.user = s_testUser;
      job.command = "python";
      job.args = {"-c", "(lambda __g, __print, __y: [[[[(lambda __after: __y(lambda __this: lambda: (__print(i)"
                        ", (sys.stderr.write('{0}'.format(i)), [(sys.stdout.flush(), (sys.stderr.flush(), (time"
                        ".sleep(1), __this())[1])[1])[1] for __g['i'] in [((i + 1))]][0])[1])[1] if ((time.time()"
                        "- start) < 10) else __after())())(lambda: None) for __g['start'] in [(time.time())]][0] "
                        "for __g['i'] in [(0)]][0] for __g['sys'] in [(__import__('sys', __g, __g))]][0] for __g["
                        "'time'] in [(__import__('time', __g, __g))]][0])(globals(), __import__('__builtin__', le"
                        "vel=0).__dict__['print'], (lambda f: (lambda x: x(x))(lambda y: f(lambda: y(y)()))))"};

      boost::shared_ptr<SubmitJobRequest> jobRequest(
               new SubmitJobRequest(1, s_testUser, s_testUser, job.toJson()));

      std::string jobId;

      communicator->onResponse = [&](const PluginResponse& response)
      {
         CHECK(response.messageType() == ResponseType::JobStateResponse);

         if (response.messageType() != ResponseType::JobStateResponse)
            return;

         const JobStateResponse& jsResponse = dynamic_cast<const JobStateResponse&>(response);

         JobPtr job;
         Error error = Job::fromJson(jsResponse.jobsJson.getValueAt(0).getObject(), &job);
         CHECK_FALSE(error);

         jobId = job->id;
      };

      // submit jobs / populate job ids
      api->handleSubmitJob(jobRequest);

      // open two output streams - one for stdout, one for stderr
      std::string stdout;
      std::string stderr;
      boost::condition_variable cond;
      boost::mutex mutex;
      int streamsComplete = 0;

      communicator->onResponse = [&](const PluginResponse& response)
      {
         CHECK(response.messageType() == ResponseType::JobOutputResponse);

         if (response.messageType() != ResponseType::JobOutputResponse)
            return;

         const JobOutputResponse& outputResponse = dynamic_cast<const JobOutputResponse&>(response);
         bool complete;
         CHECK_FALSE(json::readObject(outputResponse.data, "complete", complete));

         if (complete)
         {
            boost::unique_lock<boost::mutex> lock(mutex);
            streamsComplete++;
            if (streamsComplete == 2)
               cond.notify_all();
            return;
         }

         std::string outputType;
         std::string output;
         CHECK_FALSE(json::readObject(outputResponse.data, "outputType", outputType, "output", output));

         CHECK((outputType == "stdout" || outputType == "stderr"));

         boost::unique_lock<boost::mutex> lock(mutex);

         if (outputType == "stdout")
            stdout.append(output);
         else if (outputType == "stderr")
            stderr.append(output);
      };

      boost::shared_ptr<JobOutputRequest> outputRequest(
               new JobOutputRequest(2, s_testUser, s_testUser, "ENCODED-JOB-ID", jobId, JobOutputType::Stdout));
      boost::shared_ptr<JobOutputRequest> outputRequest2(
               new JobOutputRequest(3, s_testUser, s_testUser, "ENCODED-JOB-ID", jobId, JobOutputType::Stderr));

      api->handleGetJobOutput(outputRequest);
      api->handleGetJobOutput(outputRequest2);

      boost::unique_lock<boost::mutex> lock(mutex);
      bool timedOut = !cond.timed_wait<seconds>(lock, seconds(15), [&]{return streamsComplete == 2;});
      CHECK(!timedOut);
      CHECK(streamsComplete == 2);

      // check that output matches what we expect
      std::string expectedStdout = "0\n1\n2\n3\n4\n5\n6\n7\n8\n9\n";
      std::string expectedStderr = "0123456789";
      CHECK(stdout == expectedStdout);
      CHECK(stderr == expectedStderr);

      // cleanup output streams
      boost::shared_ptr<JobOutputRequest> cleanupOutputRequest(
               new JobOutputRequest(2, s_testUser, s_testUser, "ENCODED-JOB-ID", jobId, true));
      boost::shared_ptr<JobOutputRequest> cleanupOutputRequest2(
               new JobOutputRequest(3, s_testUser, s_testUser, "ENCODED-JOB-ID", jobId, true));

      api->handleGetJobOutput(cleanupOutputRequest);
      api->handleGetJobOutput(cleanupOutputRequest2);

      comms->waitForExit();

      cleanupJobs();
   }

   test_that("Can change job state")
   {
      MemoryFrameworkCommunicator* communicator = new MemoryFrameworkCommunicator();
      boost::shared_ptr<IFrameworkCommunicator> comms(communicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      boost::shared_ptr<Api> api(new Api("local", "localhost", s_testDir, true, hours(1), hours(1), comms, supervisor));
      REQUIRE_FALSE(api->init());

      Job job;
      job.name = "Output Job";
      job.user = s_testUser;
      job.command = "python";
      job.args = {"-c", "(lambda __g, __print, __y: [[[[(lambda __after: __y(lambda __this: lambda: (__print(i)"
                  ", (sys.stderr.write('{0}'.format(i)), [(sys.stdout.flush(), (sys.stderr.flush(), (time"
                  ".sleep(1), __this())[1])[1])[1] for __g['i'] in [((i + 1))]][0])[1])[1] if ((time.time()"
                  "- start) < 10) else __after())())(lambda: None) for __g['start'] in [(time.time())]][0] "
                  "for __g['i'] in [(0)]][0] for __g['sys'] in [(__import__('sys', __g, __g))]][0] for __g["
                  "'time'] in [(__import__('time', __g, __g))]][0])(globals(), __import__('__builtin__', le"
                  "vel=0).__dict__['print'], (lambda f: (lambda x: x(x))(lambda y: f(lambda: y(y)()))))"};

      boost::shared_ptr<SubmitJobRequest> jobRequest(
               new SubmitJobRequest(1, s_testUser, s_testUser, job.toJson()));

      std::string jobId;

      communicator->onResponse = [&](const PluginResponse& response)
      {
         CHECK(response.messageType() == ResponseType::JobStateResponse);

         if (response.messageType() != ResponseType::JobStateResponse)
            return;

         const JobStateResponse& jsResponse = dynamic_cast<const JobStateResponse&>(response);

         JobPtr job;
         Error error = Job::fromJson(jsResponse.jobsJson.getValueAt(0).getObject(), &job);
         CHECK_FALSE(error);

         jobId = job->id;
      };

      // submit jobs / populate job ids
      api->handleSubmitJob(jobRequest);

      // sleep for a second to make sure the job has had enough time to start
      boost::this_thread::sleep(seconds(1));

      // create new callback to ensure the job is retrieved
      communicator->onResponse = [&](const PluginResponse& response)
      {
         checkJobStatus(response, jobId, impls::Job::Status::Running);
      };

      // query for the job specified by the returned job id
      boost::shared_ptr<JobStateRequest> jobStateRequest(
               new JobStateRequest(2, s_testUser, s_testUser, "ENCODED-JOB-ID", jobId));
      api->handleGetJobState(jobStateRequest);

      // suspend the job
      communicator->onResponse = [&](const PluginResponse& response)
      {
         checkSuccessfulControlOperation(response);
      };
      boost::shared_ptr<JobControlRequest> controlRequest(
               new JobControlRequest(3, s_testUser, s_testUser, "ENCODED-JOB-ID", jobId, JobOperation::Suspend));
      api->handleControlJob(controlRequest);

      // ensure suspended
      communicator->onResponse = [&](const PluginResponse& response)
      {
         checkJobStatus(response, jobId, impls::Job::Status::Suspended);
      };
      boost::shared_ptr<JobStateRequest> jobStateRequest2(
               new JobStateRequest(4, s_testUser, s_testUser, "ENCODED-JOB-ID", jobId));
      api->handleGetJobState(jobStateRequest2);

      // kill the job
      communicator->onResponse = [&](const PluginResponse& response)
      {
         checkSuccessfulControlOperation(response);
      };
      boost::shared_ptr<JobControlRequest> controlRequest2(
               new JobControlRequest(5, s_testUser, s_testUser, "ENCODED-JOB-ID", jobId, JobOperation::Kill));
      api->handleControlJob(controlRequest2);

      // ensure killed
      communicator->onResponse = [&](const PluginResponse& response)
      {
         checkJobStatus(response, jobId, impls::Job::Status::Killed);
      };
      boost::shared_ptr<JobStateRequest> jobStateRequest3(
               new JobStateRequest(5, s_testUser, s_testUser, "ENCODED-JOB-ID", jobId));
      api->handleGetJobState(jobStateRequest3);

      comms->waitForExit();

      cleanupJobs();
   }

   test_that("Can stream job status")
   {
      MemoryFrameworkCommunicator* communicator = new MemoryFrameworkCommunicator();
      boost::shared_ptr<IFrameworkCommunicator> comms(communicator);
      core::system::AsioProcessSupervisor supervisor(comms->ioService());

      boost::shared_ptr<Api> api(new Api("local", "localhost", s_testDir, true, hours(1), hours(1), comms, supervisor));
      REQUIRE_FALSE(api->init());

      std::string jobId;
      boost::mutex mutex;
      boost::condition_variable cond;
      bool gotJobStatus = false;

      communicator->onResponse = [&](const PluginResponse& response)
      {
         CHECK((response.messageType() == ResponseType::JobStateResponse ||
                response.messageType() == ResponseType::JobStatusResponse));

         if (response.messageType() == ResponseType::JobStateResponse)
         {
            const JobStateResponse& jsResponse = dynamic_cast<const JobStateResponse&>(response);

            JobPtr job;
            Error error = Job::fromJson(jsResponse.jobsJson.getValueAt(0).getObject(), &job);
            CHECK_FALSE(error);

            jobId = job->id;
         }
         else if (response.messageType() == ResponseType::JobStatusResponse)
         {
            std::string status;
            CHECK_FALSE(json::readObject(response.data, "status", status));

            // wait for job to start running or suspend
            if (status == Job::Status::Running ||
                status == Job::Status::Suspended)
            {
               boost::unique_lock<boost::mutex> lock(mutex);
               gotJobStatus = true;
               cond.notify_all();
            }
         }
      };

      // start streaming job statuses
      boost::shared_ptr<JobStatusRequest> statusRequest(
               new JobStatusRequest(1, s_testUser, s_testUser, "*", "*"));
      api->handleGetJobStatus(statusRequest);

      // submit job / populate job ids
      Job job;
      job.name = "Output Job";
      job.user = s_testUser;
      job.command = "python";
      job.args = {"-c", "(lambda __g, __print, __y: [[[[(lambda __after: __y(lambda __this: lambda: (__print(i)"
                  ", (sys.stderr.write('{0}'.format(i)), [(sys.stdout.flush(), (sys.stderr.flush(), (time"
                  ".sleep(1), __this())[1])[1])[1] for __g['i'] in [((i + 1))]][0])[1])[1] if ((time.time()"
                  "- start) < 10) else __after())())(lambda: None) for __g['start'] in [(time.time())]][0] "
                  "for __g['i'] in [(0)]][0] for __g['sys'] in [(__import__('sys', __g, __g))]][0] for __g["
                  "'time'] in [(__import__('time', __g, __g))]][0])(globals(), __import__('__builtin__', le"
                  "vel=0).__dict__['print'], (lambda f: (lambda x: x(x))(lambda y: f(lambda: y(y)()))))"};

      boost::shared_ptr<SubmitJobRequest> jobRequest(
               new SubmitJobRequest(2, s_testUser, s_testUser, job.toJson()));
      api->handleSubmitJob(jobRequest);

      // wait for job to start
      boost::unique_lock<boost::mutex> lock(mutex);
      if (!gotJobStatus)
      {
         bool timedOut = !cond.timed_wait(lock, seconds(5), [&]{return gotJobStatus;});
         CHECK(!timedOut);
         CHECK(gotJobStatus);
      }
      lock.unlock();

      // suspend the job
      gotJobStatus = false;
      communicator->onResponse = [&](const PluginResponse& response)
      {
         CHECK((response.messageType() == ResponseType::JobControlResponse ||
               response.messageType() == ResponseType::JobStatusResponse));

         if (response.messageType() == ResponseType::JobStatusResponse)
         {
            std::string status;
            CHECK_FALSE(json::readObject(response.data, "status", status));

            CHECK(status == Job::Status::Suspended);

            boost::unique_lock<boost::mutex> lock(mutex);
            gotJobStatus = true;
            cond.notify_all();
         }
      };
      boost::shared_ptr<JobControlRequest> controlRequest(
               new JobControlRequest(3, s_testUser, s_testUser, "ENCODED-JOB-ID", jobId, JobOperation::Suspend));
      api->handleControlJob(controlRequest);

      // wait until we get the suspended job status
      lock.lock();
      if (!gotJobStatus)
      {
         bool timedOut = !cond.timed_wait(lock, seconds(15), [&]{return gotJobStatus;});
         CHECK(!timedOut);
         CHECK(gotJobStatus);
      }

      comms->waitForExit();

      cleanupJobs();
   }

   test_that("cleanup tests")
   {
      // this is not a test - just used to cleanup state used while testing
      //REQUIRE_FALSE(s_testDir.removeIfExists());
   }
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
