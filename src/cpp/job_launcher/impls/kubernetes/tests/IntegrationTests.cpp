/*
 * IntegrationTests.cpp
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

#include <tests/TestThat.hpp>

#include <core/Log.hpp>
#include <core/ProgramOptions.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/Process.hpp>
#include <core/system/Xdg.hpp>

// include LauncherClient
// it seems that we do our docker builds with quite an old cmake
// which doesn't like doing things the right way (commented below),
// so we hack the path to the header via relative paths
// #include <client/LauncherClient.hpp>
#include "../../../client/include/client/LauncherClient.hpp"

#include <launcher/LauncherConfig.hpp>

#include <server_core/http/SecureCookie.hpp>

#include "../Constants.hpp"
#include "../KubernetesApi.hpp"
#include "../Options.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

using namespace rstudio::core;
using namespace rstudio::core::system;
using namespace rstudio::job_launcher::client;

namespace {

class IoServiceWorker
{
public:
   IoServiceWorker()
   {
      // NOTE - we currently perform assertions in callback threads
      // Catch2 assertions are currently NOT thread safe, so this causes us to crash sometimes
      //
      // Because of this, we should ONLY start one thread here to greatly reduce our odds of
      // crashing due to multithreaded access to assertion macros
      for (int i = 0; i < 1; ++i)
      {
         threads.push_back(boost::shared_ptr<boost::thread>(
                              new boost::thread(&IoServiceWorker::workThread, this)));
      }
   }

   ~IoServiceWorker()
   {
      stopThreads();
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

   boost::asio::io_service& ioService()
   {
      return ioService_;
   }

   void stopThreads()
   {
      ioService_.stop();

      for (const boost::shared_ptr<boost::thread>& thread : threads)
      {
         // lazy check to make sure we don't attempt to join ourselves
         if (thread->get_id() != boost::this_thread::get_id())
            thread->join();
      }
   }

private:
   boost::asio::io_service ioService_;
   std::vector<boost::shared_ptr<boost::thread> > threads;
};

bool runTests()
{
   // we attempt to run the integration tests if the Kubernetes Launcher plugin is running
   std::vector<ProcessInfo> procs;
   Error error = core::system::processInfo("rstudio-kubernetes-launcher", &procs);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   return !procs.empty();
}

bool parseLauncherConfig()
{
   // read Launcher options
   job_launcher::Config& config = job_launcher::config();
   Error error = config.read();
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   return true;
}

bool parseKubernetesConfig()
{
   const char* arguments[1] = {"kubernetes-launcher-tests"};
   char** argv = const_cast<char**>(arguments);
   impls::kubernetes::Options& options = impls::kubernetes::options();

   std::ostringstream osWarnings;
   ProgramStatus status = options.read(1, argv, osWarnings);

   return !status.exit();
}

std::string s_testUser = "kubernetes-launcher-test-user";

} // anonymous namespace

test_context("KubernetesLauncherIntegrationTests")
{
   // this is not a test - just used to initialize state to begin testing
   test_that("Initialize")
   {
      // ensure we are root - required to get the correct secure cookie key
      bool isRoot = effectiveUserIsRoot();
      CHECK(isRoot);
      if (!isRoot)
         ::_exit(1);

      // initialize a stderr logger in case we need to log any errors that occur
      initializeStderrLog("kubernetes-launcher-tests", log::LogLevel::INFO, false);

      // create a test user for the integration tests
      ProcessResult result;
      ProcessOptions options;
      options.threadSafe = true;
      REQUIRE_FALSE(core::system::runCommand("useradd " + s_testUser, options, &result));

      // initialize secure cookie key (needed for Launcher authorization)
      REQUIRE_FALSE(http::secure_cookie::initialize());
   }

   // test case for https://github.com/rstudio/rstudio-pro/issues/2056
   test_that("Can output stream quickly exiting job")
   {
      // perform initial setup
      if (!runTests())
         return;

      if (!parseLauncherConfig())
         return;

      // initialize LauncherClient to connect to locally running Launcher
      IoServiceWorker worker;
      boost::shared_ptr<LauncherClient> pClient =
            boost::make_shared<LauncherClient>(worker.ioService(),
                                               config().address(),
                                               config().port(),
                                               config().enableSsl(),
                                               false);

      // check to make sure the Kubernetes cluster is running
      boost::mutex mutex;
      boost::condition_variable cond;
      bool operationComplete = false;
      Error lastError = Success();

      auto onGetCluster = [&](const json::Object& clusterObj)
      {
         LOCK_MUTEX(mutex)
         {
            operationComplete = true;
            cond.notify_all();
         }
         END_LOCK_MUTEX
      };

      auto onError = [&](const Error& error)
      {
         LOCK_MUTEX(mutex)
         {
            operationComplete = true;
            lastError = error;
            cond.notify_all();
         }
         END_LOCK_MUTEX
      };

      pClient->getCluster("Kubernetes", s_testUser, onGetCluster, onError);

      boost::unique_lock<boost::mutex> lock(mutex);
      if (!operationComplete)
      {
         bool timedOut = !cond.timed_wait(lock, boost::posix_time::seconds(5), [&]{return operationComplete;});
         REQUIRE(!timedOut);
      }

      REQUIRE(operationComplete);

      if (lastError)
         LOG_ERROR(lastError);
      REQUIRE_FALSE(lastError);

      operationComplete = false;
      lock.unlock();

      // submit an initial simple job to make sure Kubernetes has our container image cached
      // this primes us to be able to quickly start a similar job so we can test output stream functionality
      impls::Job job;
      job.command = "echo foo";
      job.cluster = "Kubernetes";
      job.name = "KubernetesIntegrationTest OutputStream 1";

      impls::Container container;
      container.image = "centos:8";
      job.container = container;

      std::string firstJobId;
      auto onSubmitJob = [&](std::string* pOutId,
                             const impls::JobPtr& pSubmittedJob)
      {
         LOCK_MUTEX(mutex)
         {
            *pOutId = pSubmittedJob->id;
            operationComplete = true;
            cond.notify_all();
         }
         END_LOCK_MUTEX
      };

      client::GetJobCompletionHandler onJobSubmitted = boost::bind<void>(onSubmitJob, &firstJobId, _1);
      pClient->submitJob(s_testUser, job, onJobSubmitted, onError);

      lock.lock();
      if (!operationComplete)
      {
         bool timedOut = !cond.timed_wait(lock, boost::posix_time::seconds(5), [&]{return operationComplete;});
         REQUIRE(!timedOut);
      }

      REQUIRE(operationComplete);

      if (lastError)
         LOG_ERROR(lastError);
      REQUIRE_FALSE(lastError);

      operationComplete = false;
      lock.unlock();

      // now that the first test job is submitted, wait for it to finish before submitting the next one
      auto onJobStatus = [&](std::string awaitingJobId,
                             const json::Object& jobStatus) -> bool
      {
         if (jobStatus.isEmpty())
         {
            // status stream ended unexpectedly
            LOCK_MUTEX(mutex)
            {
               lastError = systemError(boost::system::errc::connection_reset,
                                       "Status stream ended prematurely",
                                       ERROR_LOCATION);
               operationComplete = true;
               cond.notify_all();
            }
            END_LOCK_MUTEX
            return false;
         }

         // fetch the details of the update from the json object
         std::string jobId, status;
         Error error = json::readObject(jobStatus, "id", jobId, "status", status);
         if (error)
         {
            LOCK_MUTEX(mutex)
            {
               lastError = error;
               operationComplete = true;
               cond.notify_all();
            }
            END_LOCK_MUTEX

            return false;
         }

         if (jobId == awaitingJobId && status == "Finished")
         {
            LOCK_MUTEX(mutex)
            {
               operationComplete = true;
               cond.notify_all();
            }
            END_LOCK_MUTEX

            return false;
         }

         return true;
      };

      client::StreamHandlePtr pStreamHandle;
      pClient->getJobsStatus(s_testUser, boost::bind<bool>(onJobStatus, firstJobId, _1), onError, &pStreamHandle);

      lock.lock();
      if (!operationComplete)
      {
         bool timedOut = !cond.timed_wait(lock, boost::posix_time::seconds(120), [&]{return operationComplete;});
         REQUIRE(!timedOut);
      }

      REQUIRE(operationComplete);

      if (lastError)
         LOG_ERROR(lastError);
      REQUIRE_FALSE(lastError);

      operationComplete = false;
      lock.unlock();

      // okay, we're ready to test the output stream behavior now!
      // the steps we need to take are:
      // 1. Submit job (which terminates quickly)
      // 2. Immediately start output stream
      // 3. Verify that we get the expected job output, and the stream completes
      // if things hang in step 3, we are experiencing the behavior in the aforementioned linked GitHub issue

      // step 1 (submit quickly terminating job)
      job.name = "KubernetesIntegrationTest OutputStream 2";

      std::string secondJobId;
      onJobSubmitted = boost::bind<void>(onSubmitJob, &secondJobId, _1);
      pClient->submitJob(s_testUser, job, onJobSubmitted, onError);

      lock.lock();
      if (!operationComplete)
      {
         bool timedOut = !cond.timed_wait(lock, boost::posix_time::seconds(5), [&]{return operationComplete;});
         REQUIRE(!timedOut);
      }

      REQUIRE(operationComplete);

      if (lastError)
         LOG_ERROR(lastError);
      REQUIRE_FALSE(lastError);

      operationComplete = false;
      lock.unlock();

      // step 2 (immediately start output stream)
      std::string fullOutput;
      auto onJobOutput = [&](const json::Object& outputObj) -> bool
      {
         if (outputObj.isEmpty())
         {
            LOCK_MUTEX(mutex)
            {
               lastError = systemError(boost::system::errc::connection_reset,
                                       "Output stream ended prematurely",
                                       ERROR_LOCATION);
               operationComplete = true;
               cond.notify_all();
            }
            END_LOCK_MUTEX

            return false;
         }

         std::string output;
         Error error = json::readObject(outputObj, "output", output);
         if (error)
         {
            LOCK_MUTEX(mutex)
            {
               lastError = systemError(boost::system::errc::connection_reset,
                                       "Output stream sent back invalid object: " + outputObj.write(),
                                       ERROR_LOCATION);
               operationComplete = true;
               cond.notify_all();
            }
            END_LOCK_MUTEX

            return false;
         }

         // step 3 - notify if we get the output we are expecting
         fullOutput += output;
         if (fullOutput == "foo\n")
         {
            LOCK_MUTEX(mutex)
            {
               operationComplete = true;
               cond.notify_all();
            }
            END_LOCK_MUTEX

            return false;
         }

         return true;
      };

      pClient->getJobOutput(secondJobId, s_testUser, onJobOutput, onError, &pStreamHandle);

      lock.lock();
      if (!operationComplete)
      {
         bool timedOut = !cond.timed_wait(lock, boost::posix_time::seconds(60), [&]{return operationComplete;});

         // the ultimate verification of step 3 - this fails in Launcher versions that do not have the fix for
         // the aforementioned GitHub issue
         REQUIRE(!timedOut);
      }

      REQUIRE(operationComplete);

      if (lastError)
         LOG_ERROR(lastError);
      REQUIRE_FALSE(lastError);

      operationComplete = false;
      lock.unlock();
   }

   // test case for https://github.com/rstudio/rstudio-pro/issues/2334
   test_that("No parse error after submitting several extremely large jobs")
   {
      if (!runTests())
         return;

      if (!parseLauncherConfig())
         return;

      if (!parseKubernetesConfig())
         return;

      // initialize LauncherClient to connect to locally running Launcher
      IoServiceWorker worker;
      boost::shared_ptr<LauncherClient> pClient =
            boost::make_shared<LauncherClient>(worker.ioService(),
                                               config().address(),
                                               config().port(),
                                               config().enableSsl(),
                                               false);

      // check to make sure the Kubernetes cluster is running
      boost::mutex mutex;
      boost::condition_variable cond;
      bool operationComplete = false;
      Error lastError = Success();

      auto onGetCluster = [&](const json::Object& clusterObj)
      {
         LOCK_MUTEX(mutex)
         {
            operationComplete = true;
            cond.notify_all();
         }
         END_LOCK_MUTEX
      };

      auto onError = [&](const Error& error)
      {
         LOCK_MUTEX(mutex)
         {
            operationComplete = true;
            lastError = error;
            cond.notify_all();
         }
         END_LOCK_MUTEX
      };

      pClient->getCluster("Kubernetes", s_testUser, onGetCluster, onError);

      boost::unique_lock<boost::mutex> lock(mutex);
      if (!operationComplete)
      {
         bool timedOut = !cond.timed_wait(lock, boost::posix_time::seconds(5), [&]{return operationComplete;});
         REQUIRE(!timedOut);
      }

      REQUIRE(operationComplete);

      if (lastError)
         LOG_ERROR(lastError);
      REQUIRE_FALSE(lastError);

      operationComplete = false;
      lock.unlock();

      // submit hundreds of jobs before checking to see if we get a proper collection back from Kubernetes
      impls::Job job;
      job.command = "echo foo";
      job.cluster = "Kubernetes";
      job.name = "KubernetesIntegrationTest GetCollectionParseError";

      impls::Container container;
      container.image = "centos:8";
      job.container = container;

      std::string envVal;
      envVal.reserve(500000);
      for (int i = 0; i < 500000; ++i)
         envVal.push_back('x');

      job.environment.push_back({"test", envVal});

      int numSubmitted = 0;
      client::GetJobCompletionHandler onSubmitJob = [&](const impls::JobPtr& pSubmittedJob)
      {
         LOCK_MUTEX(mutex)
         {
            if (++numSubmitted == 8)
            {
               operationComplete = true;
               cond.notify_all();
            }
         }
         END_LOCK_MUTEX
      };

      for (int i = 0; i < 8; ++i)
         pClient->submitJob(s_testUser, job, onSubmitJob, onError);

      lock.lock();
      if (!operationComplete)
      {
         bool timedOut = !cond.timed_wait(lock, boost::posix_time::seconds(300), [&]{return operationComplete;});
         REQUIRE(!timedOut);
      }

      REQUIRE(operationComplete);

      if (lastError)
         LOG_ERROR(lastError);
      REQUIRE_FALSE(lastError);

      REQUIRE(numSubmitted == 8);

      operationComplete = false;
      lock.unlock();

      // verify that we can successfully pull down the jobs from Kubernetes directly
      // this fails prior to implementing the bug fix for the aforementioned GitHub issue
      boost::shared_ptr<KubernetesApi> pApi = boost::make_shared<KubernetesApi>(
               worker.ioService(),
               options().apiUrl(),
               options().authToken(),
               options().kubernetesNamespace(),
               options().verifySslCerts(),
               options().certificateAuthority(),
               options().fetchLimit());


      lastError = pApi->initialize();
      if (lastError)
         LOG_ERROR(lastError);

      REQUIRE_FALSE(lastError);

      auto onGetJobs = [&](const json::Array& jobs)
      {
         // if we got this far, it worked - jobs were pulled down successfully!
      };

      auto onJobsError = [&](const Error& error)
      {
         LOG_ERROR(error);

         // test has failed
         REQUIRE(false);
      };

      pApi->getJobsSync(onGetJobs, onJobsError);
   }
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
