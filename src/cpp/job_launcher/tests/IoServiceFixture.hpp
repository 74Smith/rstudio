/*
 * IoServiceFixture.cpp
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

#ifndef LAUNCHER_TESTS_IO_SERVICE_FIXTURE_HPP
#define LAUNCHER_TESTS_IO_SERVICE_FIXTURE_HPP

#include <boost/asio.hpp>
#include <boost/foreach.hpp>
#include <boost/thread.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

struct IoServiceFixture
{
   static const int threadCount = 4;

   boost::asio::io_service ioService;
   boost::asio::io_service::work work;
   std::vector<boost::shared_ptr<boost::thread> > threads;

   void runServiceThread()
   {
      ioService.run();
   }

   IoServiceFixture(int numThreads = threadCount) :
      ioService(), work(ioService)
   {
      for (int i = 0; i < numThreads; ++i)
      {
         threads.push_back(boost::shared_ptr<boost::thread>(
                              new boost::thread(boost::bind(&IoServiceFixture::runServiceThread, this))));
      }
   }

   ~IoServiceFixture()
   {
      ioService.stop();
      BOOST_FOREACH(const boost::shared_ptr<boost::thread>& thread, threads)
      {
         thread->join();
      }
   }
};

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_TESTS_IO_SERVICE_FIXTURE_HPP
