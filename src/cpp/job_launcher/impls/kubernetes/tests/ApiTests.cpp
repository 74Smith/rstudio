/*
 * ApiTests.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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
#include <core/FileLogWriter.hpp>
#include <core/FileSerializer.hpp>
#include <core/system/FileMode.hpp>
#include <core/system/PosixSystem.hpp>

#include <impls/FrameworkCommunicator.hpp>
#include <launcher/Util.hpp>

#include "../Api.hpp"

#include <tests/TestThat.hpp>

using namespace rstudio::core;
using namespace boost::posix_time;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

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

test_context("KubernetesLauncherApiTests")
{
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
