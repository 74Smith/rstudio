/*
 * IoServiceFixture.cpp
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

#ifndef SPAWNER_TESTS_IO_SERVICE_FIXTURE_HPP
#define SPAWNER_TESTS_IO_SERVICE_FIXTURE_HPP

#include <boost/asio.hpp>
#include <boost/thread.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

struct IoServiceFixture
{
   boost::asio::io_service ioService;
   boost::asio::io_service::work work;
   boost::shared_ptr<boost::thread> pThread;

   void runServiceThread()
   {
      ioService.run();
   }

   IoServiceFixture() :
      ioService(), work(ioService),
      pThread(new boost::thread(boost::bind(&IoServiceFixture::runServiceThread, this)))
   {
   }

   ~IoServiceFixture()
   {
      ioService.stop();
      pThread->join();
   }
};

} // namespace plugins
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_TESTS_IO_SERVICE_FIXTURE_HPP
