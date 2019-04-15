/*
 * LocalResourceUtilizationStream.cpp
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

#include "LocalResourceUtilizationStream.hpp"

#include <boost/asio.hpp>
#include <boost/bind.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

using namespace core;
using namespace plugins;
namespace json = rapid_json;

LocalResourceUtilizationStream::LocalResourceUtilizationStream(pid_t pid,
                                                               uint64_t requestId,
                                                               boost::asio::io_service& ioService,
                                                               OnResourceStreamDataFunc onData) :
   ResourceUtilizationStream(requestId, ioService, onData), resourceUtilization_(pid), timer_(ioService)
{
}

Error LocalResourceUtilizationStream::init()
{
   Error error = resourceUtilization_.init();
   if (error)
      return error;

   startTimer();

   return Success();
}

void LocalResourceUtilizationStream::startTimer()
{
   timer_.expires_from_now(boost::posix_time::seconds(3));
   timer_.async_wait(boost::bind(&LocalResourceUtilizationStream::onTimerCallback,
                                 boost::weak_ptr<LocalResourceUtilizationStream>(shared_from_this()),
                                 boost::asio::placeholders::error));
}

void LocalResourceUtilizationStream::onTimerCallback(
      const boost::weak_ptr<LocalResourceUtilizationStream>& instance, const boost::system::error_code& ec)
{
   // invoke instance method if pointer is still alive
   if (boost::shared_ptr<LocalResourceUtilizationStream> stream = instance.lock())
   {
      stream->onTimer(ec);
   }
}

void LocalResourceUtilizationStream::onTimer(const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   double cpuPercent = 0.0;
   double cpuSeconds = 0.0;
   double virtualMemMb = 0.0;
   double physicalMemMb = 0.0;

   // collect metrics
   if (resourceUtilization_.getCpuPercent(&cpuPercent)              ||
       resourceUtilization_.getCpuElapsedTimeSeconds(&cpuSeconds)   ||
       resourceUtilization_.getVirtualMemoryUsageMB(&virtualMemMb)  ||
       resourceUtilization_.getPhysicalMemoryUsageMB(&physicalMemMb) )
   {
      // at least one of the metrics collections was unsuccessful
      // this likely means the process has exited

      // send a response indicating completion of the stream
      reportMetrics(json::Object(), true);
   }
   else
   {
      // stream collection was successful - write the response to the framework
      json::Object resourceUtilPayload;
      resourceUtilPayload[ResourceUtilizationStream::Type::CpuPercent] = cpuPercent;
      resourceUtilPayload[ResourceUtilizationStream::Type::CpuTime] = cpuSeconds;
      resourceUtilPayload[ResourceUtilizationStream::Type::VirtualMemory] = virtualMemMb;
      resourceUtilPayload[ResourceUtilizationStream::Type::ResidentMemory] = physicalMemMb;

      reportMetrics(resourceUtilPayload, false);

      // keep ticking the timer while this stream is active
      startTimer();
   }
}

void LocalResourceUtilizationStream::cleanup()
{
   timer_.cancel();
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
