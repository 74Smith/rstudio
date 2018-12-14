/*
 * ResourceUtilizationStream.cpp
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

#include <impls/ResourceUtilizationStream.hpp>

#include <boost/bind.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

using namespace core;
using namespace plugins;
namespace json = rapid_json;

ResourceUtilizationStream::ResourceUtilizationStream(uint64_t requestId,
                                                     boost::asio::io_service& ioService,
                                                     OnResourceStreamDataFunc onData) :
   ioService_(ioService), onData_(onData), cleanedUp_(false)
{
   addRequestId(requestId);
}

void ResourceUtilizationStream::reportMetrics(const json::Object& metrics, bool complete)
{
   boost::unique_lock<boost::mutex> lock(mutex_);
   std::vector<StreamSequence> sequences = sequencesVector();

   // advance sequence counts
   for (auto& pair : sequences_)
      ++pair.second.seqId;

   lock.unlock();

   // notify listener of latest data
   ioService_.post(boost::bind(onData_, sequences, metrics, complete));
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

bool ResourceUtilizationStream::removeRequestId(uint64_t requestId)
{
   boost::unique_lock<boost::mutex> lock(mutex_);
   sequences_.erase(requestId);

   if (sequences_.empty())
   {
      // signal to implementation that we should clean up since there are no more listeners

      if (cleanedUp_)
         return true;

      // only call cleanup once
      cleanup();
      cleanedUp_ = true;

      return true;
   }

   return false;
}

} // namespace impls
} // namespace job_launcher
} // namespace rstudio
