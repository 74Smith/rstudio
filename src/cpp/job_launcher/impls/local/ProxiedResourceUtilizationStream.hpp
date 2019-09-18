/*
 * ProxiedResourceUtilizationStream.hpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

#ifndef LAUNCHER_IMPLS_PROXIED_RESOURCE_UTIL_STREAM_HPP
#define LAUNCHER_IMPLS_PROXIED_RESOURCE_UTIL_STREAM_HPP

#include <list>

#include <boost/enable_shared_from_this.hpp>

#include <core/Error.hpp>
#include <core/http/Response.hpp>

#include <impls/ResourceUtilizationStream.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

class ProxiedResourceUtilizationStream
      : public ResourceUtilizationStream,
        public boost::enable_shared_from_this<ProxiedResourceUtilizationStream>
{
public:
   ProxiedResourceUtilizationStream(uint64_t requestId,
                                    const std::vector<std::string>& ipAddresses,
                                    const std::string& encodedJobId,
                                    boost::asio::io_service& ioService,
                                    OnResourceStreamDataFunc onData);

   virtual ~ProxiedResourceUtilizationStream() {}

   virtual core::Error init();

protected:
   virtual void cleanup();

private:
   std::list<std::string> ipAddresses_;
   std::string encodedJobId_;

   void connectToStream();

   static void onErrorCallback(const boost::weak_ptr<ProxiedResourceUtilizationStream>& weak,
                               const core::Error& error);
   void onError(const core::Error& error);

   static bool onChunkCallback(const boost::weak_ptr<ProxiedResourceUtilizationStream>& weak,
                               const core::http::Response& response,
                               const std::string& chunk);
   bool onChunk(const core::http::Response& response,
                const std::string& chunk);
};

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_PROXIED_RESOURCE_UTIL_STREAM_HPP
