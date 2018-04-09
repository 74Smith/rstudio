/*
 * KubernetesResourceUtilizationStream.hpp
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

#ifndef SPAWNER_IMPLS_KUBERNETES_RESOURCE_UTIL_STREAM_HPP
#define SPAWNER_IMPLS_KUBERNETES_RESOURCE_UTIL_STREAM_HPP

#include <map>
#include <vector>

#include <boost/asio/deadline_timer.hpp>
#include <boost/enable_shared_from_this.hpp>
#include <boost/function.hpp>

#include <core/Error.hpp>

#include <impls/ResourceUtilizationStream.hpp>

#include "KubernetesApi.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace kubernetes {

class KubernetesResourceUtilizationStream
      : public ResourceUtilizationStream,
        public boost::enable_shared_from_this<KubernetesResourceUtilizationStream>
{
public:
   KubernetesResourceUtilizationStream(const std::string& jobId,
                                       uint64_t requestId,
                                       KubernetesApiPtr& api,
                                       OnResourceStreamDataFunc onData);

   virtual ~KubernetesResourceUtilizationStream() {}
   core::Error init();

protected:
   virtual void cleanup();

private:
   typedef boost::shared_ptr<KubernetesResourceUtilizationStream> SharedThis;

   std::string jobId_;
   KubernetesApiPtr api_;
   boost::asio::deadline_timer timer_;

   void startTimer(const boost::posix_time::seconds& seconds);
   static void onTimerCallback(const boost::weak_ptr<KubernetesResourceUtilizationStream>& instance,
                               const boost::system::error_code& ec);
   void onError(const core::Error& error);

   void getMetrics();
   int getWindowSeconds(const std::string& window);
   void emitResourceUtilization(const std::string& cpu, const std::string& memory);
};

} // namespace kubernetes
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_KUBERNETES_RESOURCE_UTIL_STREAM_HPP
