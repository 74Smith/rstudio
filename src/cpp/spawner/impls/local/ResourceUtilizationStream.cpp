/*
 * ResourceUtilizationStream.cpp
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

#include <boost/asio.hpp>
#include <boost/bind.hpp>

#include "ResourceUtilizationStream.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

using namespace core;
using namespace plugins;

ResourceUtilizationStream::ResourceUtilizationStream(pid_t pid, uint64_t requestId,
                                                     boost::asio::io_service& ioService,
                                                     OnStreamDataFunc onData) :
   ioService_(ioService), onData_(onData), resourceUtilization_(pid), timer_(ioService)
{
   addRequestId(requestId);
}

Error ResourceUtilizationStream::init()
{
   Error error = resourceUtilization_.init();
   if (error)
      return error;

   startTimer();

   return Success();
}

void ResourceUtilizationStream::startTimer()
{
   timer_.expires_from_now(boost::posix_time::seconds(1));
   timer_.async_wait(boost::bind(&ResourceUtilizationStream::onTimerCallback,
                                 boost::weak_ptr<ResourceUtilizationStream>(shared_from_this()),
                                 boost::asio::placeholders::error));
}

void ResourceUtilizationStream::onTimerCallback(
      const boost::weak_ptr<ResourceUtilizationStream>& instance, const boost::system::error_code& ec)
{
   // invoke instance method if pointer is still alive
   if (boost::shared_ptr<ResourceUtilizationStream> stream = instance.lock())
   {
      stream->onTimer(ec);
   }
}

void ResourceUtilizationStream::onTimer(const boost::system::error_code& ec)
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
      reportMetrics(cpuPercent, cpuSeconds, virtualMemMb, physicalMemMb, true);
   }
   else
   {
      // stream collection was successful - write the response to the framework
      reportMetrics(cpuPercent, cpuSeconds, virtualMemMb, physicalMemMb, false);

      // keep ticking the timer while this stream is active
      startTimer();
   }
}

void ResourceUtilizationStream::reportMetrics(double cpuPercent, double cpuSeconds,
                                              double virtualMemMb, double physicalMemMb,
                                              bool complete)
{
   json::Object resourceUtilPayload;
   resourceUtilPayload["cpuPercent"] = cpuPercent;
   resourceUtilPayload["cpuTime"] = cpuSeconds;
   resourceUtilPayload["virtualMemory"] = virtualMemMb;
   resourceUtilPayload["residentMemory"] = physicalMemMb;

   boost::unique_lock<boost::mutex> lock(mutex_);
   std::vector<StreamSequence> sequences = sequencesVector();

   // advance sequence counts
   for (auto& pair : sequences_)
      ++pair.second.seqId;

   lock.unlock();

   // notify listener of latest data
   ioService_.post(boost::bind(onData_, sequences, resourceUtilPayload, complete));
}

std::vector<StreamSequence> ResourceUtilizationStream::sequencesVector() const
{
   // return a vector of map keys
   std::vector<StreamSequence> sequences;

   std::transform(sequences_.begin(), sequences_.end(),
                  std::back_inserter(sequences),
                  boost::bind(&std::map<uint64_t,StreamSequence>::value_type::second,_1));

   return sequences;
}

void ResourceUtilizationStream::addRequestId(uint64_t requestId)
{
   StreamSequence sequence;
   sequence.requestId = requestId;
   sequence.seqId = 1;

   boost::unique_lock<boost::mutex> lock(mutex_);
   sequences_.insert({requestId, sequence});
}

void ResourceUtilizationStream::removeRequestId(uint64_t requestId)
{
   boost::unique_lock<boost::mutex> lock(mutex_);
   sequences_.erase(requestId);
}

} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio
