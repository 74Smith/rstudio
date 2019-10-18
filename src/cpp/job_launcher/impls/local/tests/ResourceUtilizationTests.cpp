/*
 * ResourceUtilizationTests.cpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#include <iostream>

#include <boost/thread.hpp>

#include <core/system/PosixChildProcess.hpp>
#include <core/system/PosixProcess.hpp>

#include <tests/TestThat.hpp>

#include "../ResourceUtilization.hpp"

using namespace rstudio::core;
using namespace boost::posix_time;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

using namespace core;
using namespace core::system;

struct IoServiceFixture
{
   boost::asio::io_service ioService;
   boost::asio::io_service::work work;
   std::vector<boost::shared_ptr<boost::thread> > threads;

   void runServiceThread()
   {
      ioService.run();
   }

   IoServiceFixture() :
      ioService(), work(ioService)
   {
      threads.push_back(boost::shared_ptr<boost::thread>(
                           new boost::thread(boost::bind(&IoServiceFixture::runServiceThread, this))));
   }

   ~IoServiceFixture()
   {
      ioService.stop();
      for (const boost::shared_ptr<boost::thread>& thread : threads)
      {
         thread->join();
      }
   }
};

test_context("ResourceUtilizationTests")
{
   test_that("Initialize")
   {
      core::log::setLogLevel(core::log::LogLevel::INFO);
      core::log::setProgramId("local-launcher-tests");
      core::system::initializeStderrLog("local-launcher-tests", core::log::LogLevel::INFO);
   }

   test_that("Can retrieve cpu values over time")
   {
      IoServiceFixture fixture;
      boost::shared_ptr<AsioProcessSupervisor> supervisor(new AsioProcessSupervisor(fixture.ioService));

      std::string command = "python -c \"import time\n\nwhile True:\n   for i in range(10):\n"
                            "      print(i)\"";

      boost::shared_ptr<AsioAsyncChildProcess> proc;
      boost::mutex mutex;
      bool exited = false;

      ProcessCallbacks callbacks;
      callbacks.onExit = [&](int exitCode)
      {
         boost::unique_lock<boost::mutex> lock(mutex);
         exited = true;
      };

      ProcessOptions options;
      options.threadSafe = true;

      supervisor->runCommand(command, options, callbacks, &proc);

      ResourceUtilization resources(proc->pid());
      Error error = resources.init();
      REQUIRE_FALSE(error);

      int numPasses = 0;
      double lastCpuSeconds = 0.0;

      double totalCpuUsage = 0.0;

      while (true)
      {
         boost::unique_lock<boost::mutex> lock(mutex);
         if (exited)
            break;

         double cpuUsage = 0.0;
         Error error = resources.getCpuPercent(&cpuUsage);
         if (error)
            LOG_ERROR(error);

         double cpuSeconds = 0.0;
         error = resources.getCpuElapsedTimeSeconds(&cpuSeconds);
         if (error)
            LOG_ERROR(error);

         totalCpuUsage += cpuUsage;

         CHECK(cpuSeconds >= lastCpuSeconds);
         CHECK(cpuSeconds < 10.0);

         std::cout << cpuUsage << " " << cpuSeconds << std::endl;
         if (++numPasses == 3) break;
         boost::this_thread::sleep(boost::posix_time::seconds(3));
      }

      double avgCpuUsage = totalCpuUsage / 3.0;
      CHECK((avgCpuUsage > 0.0 && avgCpuUsage <= 100.0));

      CHECK_FALSE(proc->terminate());
      supervisor->wait();
   }

   test_that("Can retrieve accurate memory values")
   {
      IoServiceFixture fixture;
      boost::shared_ptr<AsioProcessSupervisor> supervisor(new AsioProcessSupervisor(fixture.ioService));

      std::string command = "python -c \"import time\n\nwhile True:\n   for i in range(10):\n"
                            "      print(i)\"";

      boost::shared_ptr<AsioAsyncChildProcess> proc;
      boost::mutex mutex;
      bool exited = false;

      ProcessCallbacks callbacks;
      callbacks.onExit = [&](int exitCode)
      {
         boost::unique_lock<boost::mutex> lock(mutex);
         exited = true;
      };

      ProcessOptions options;
      options.threadSafe = true;

      supervisor->runCommand(command, options, callbacks, &proc);

      ResourceUtilization resources(proc->pid());
      Error error = resources.init();
      REQUIRE_FALSE(error);

      int numPasses = 0;
      while (true)
      {
         boost::unique_lock<boost::mutex> lock(mutex);
         if (exited)
            break;

         double physicalMem = 0.0;
         Error error = resources.getPhysicalMemoryUsageMB(&physicalMem);
         REQUIRE_FALSE(error);

         double virtualMem = 0.0;
         error = resources.getVirtualMemoryUsageMB(&virtualMem);
         REQUIRE_FALSE(error);

         CHECK(physicalMem > 0.0);
         CHECK(virtualMem > 0.0);
         CHECK(virtualMem >= physicalMem);

         std::cout << virtualMem << " " << physicalMem << std::endl;
         if (++numPasses == 3) break;
         boost::this_thread::sleep(boost::posix_time::seconds(3));
      }

      CHECK_FALSE(proc->terminate());
      supervisor->wait();
   }
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
