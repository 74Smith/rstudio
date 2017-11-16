/*
 * ResourceUtilizationStream.hpp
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

#ifndef SPAWNER_IMPLS_LOCAL_RESOURCE_UTIL_STREAM_HPP
#define SPAWNER_IMPLS_LOCAL_RESOURCE_UTIL_STREAM_HPP

#include <map>
#include <vector>

#include <boost/asio/deadline_timer.hpp>
#include <boost/enable_shared_from_this.hpp>
#include <boost/function.hpp>
#include <boost/thread/mutex.hpp>

#include <core/Error.hpp>

#include <spawner/plugins/PluginResponse.hpp>

#include "ResourceUtilization.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

typedef boost::function<void(const std::vector<plugins::StreamSequence>&,
                             core::json::Object& object, bool complete)> OnStreamDataFunc;

class ResourceUtilizationStream : public boost::enable_shared_from_this<ResourceUtilizationStream>
{
public:
   ResourceUtilizationStream(pid_t pid, uint64_t requestId,
                             boost::asio::io_service& ioService,
                             OnStreamDataFunc onData);

   core::Error init();
   void addRequestId(uint64_t requestId);
   void removeRequestId(uint64_t requestId);

private:
   boost::asio::io_service& ioService_;
   OnStreamDataFunc onData_;
   ResourceUtilization resourceUtilization_;
   boost::asio::deadline_timer timer_;
   std::map<uint64_t, plugins::StreamSequence> sequences_;

   boost::mutex mutex_;

   void startTimer();
   static void onTimerCallback(const boost::weak_ptr<ResourceUtilizationStream>& instance,
                               const boost::system::error_code& ec);
   void onTimer(const boost::system::error_code& ec);
   void reportMetrics(double cpuPercent, double cpuSeconds, double virtualMemMb,
                      double physicalMemMb, bool complete);

   std::vector<plugins::StreamSequence> sequencesVector() const;
};

} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_LOCAL_RESOURCE_UTIL_STREAM_HPP
