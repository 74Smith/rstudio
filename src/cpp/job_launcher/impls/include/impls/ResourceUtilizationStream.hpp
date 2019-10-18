/*
 * ResourceUtilizationStream.hpp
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

#ifndef LAUNCHER_IMPLS_RESOURCE_UTIL_STREAM_HPP
#define LAUNCHER_IMPLS_RESOURCE_UTIL_STREAM_HPP

#include <map>
#include <vector>

#include <boost/asio.hpp>
#include <boost/function.hpp>
#include <boost/thread/mutex.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/json/Json.hpp>

#include <launcher/plugins/PluginResponse.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

typedef boost::function<void(const std::vector<plugins::StreamSequence>&,
                             core::json::Object& object, bool complete)> OnResourceStreamDataFunc;

class ResourceUtilizationStream
{
public:
   struct Type
   {
      static constexpr const char* CpuPercent = "cpuPercent";
      static constexpr const char* CpuTime = "cpuTime";
      static constexpr const char* ResidentMemory = "residentMemory";
      static constexpr const char* VirtualMemory = "virtualMemory";
   };

   ResourceUtilizationStream(uint64_t requestId,
                             boost::asio::io_service& ioService,
                             OnResourceStreamDataFunc onData);

   virtual ~ResourceUtilizationStream() {}

   virtual core::Error init() = 0;

   void addRequestId(uint64_t requestId);
   bool removeRequestId(uint64_t requestId);

protected:
   void reportMetrics(const core::json::Object& metrics, bool complete);
   virtual void cleanup() = 0;

   boost::asio::io_service& ioService_;

private:
   OnResourceStreamDataFunc onData_;
   std::map<uint64_t, plugins::StreamSequence> sequences_;

   boost::mutex mutex_;
   bool cleanedUp_;

   std::vector<plugins::StreamSequence> sequencesVector() const;
};

} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_RESOURCE_UTIL_STREAM_HPP
