/*
 * FrameworkCommunicator.cpp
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

#include <string>

#include <boost/foreach.hpp>

#include <core/Log.hpp>

#include <impls/FrameworkCommunicator.hpp>

namespace rstudio {
namespace spawner {
namespace impls {

using namespace core;

Error FrameworkCommunicator::start()
{
   // start threads to handle processing of ioservice work items
   for (unsigned int i = 0; i < numThreads_; ++i)
   {
      // run the thread
      boost::shared_ptr<boost::thread> pThread(
               new boost::thread(&FrameworkCommunicator::runServiceThread, shared_from_this()));

      // add to list of threads
      threads_.push_back(pThread);
   }

   return Success();
}

void FrameworkCommunicator::runServiceThread()
{
   // create a work item to ensure that we do not exit when we run out
   // of callbacks to run - we want to keep running until explicitly stopped
   boost::asio::io_service::work work(ioService_);

   ioService_.run();
}

void FrameworkCommunicator::stop()
{
   LOG_INFO_MESSAGE("Stopping FrameworkCommunicator");

   // stop our io_service
   ioService_.stop();

   // wait for all of our threads to exit
   BOOST_FOREACH(const boost::shared_ptr<boost::thread>& thread, threads_)
   {
      thread->join();
   }
}

} // namespace impls
} // namespace spawner
} // namespace rstudio
