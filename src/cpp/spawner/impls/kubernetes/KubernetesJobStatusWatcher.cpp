/*
 * KubernetesJobStatusWatcher.cpp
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

#include "KubernetesJobStatusWatcher.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace kubernetes {

using namespace rstudio::core;

KubernetesJobStatusWatcher::KubernetesJobStatusWatcher(const KubernetesApiPtr& api,
                                                       const JobStatusNotifierPtr& notifier) :
   api_(api), notifier_(notifier), numFailures_(0)
{
}

Error KubernetesJobStatusWatcher::initialize()
{
   streamHandle_ = api_->watchPods(boost::bind(&KubernetesJobStatusWatcher::onPodUpdateCallback,
                                               boost::weak_ptr<KubernetesJobStatusWatcher>(shared_from_this()),
                                               _1),
                                   boost::bind(&KubernetesJobStatusWatcher::onErrorCallback,
                                               boost::weak_ptr<KubernetesJobStatusWatcher>(shared_from_this()),
                                               _1));
   return Success();
}

void KubernetesJobStatusWatcher::onPodUpdateCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                                     const core::json::Object& podUpdate)
{
   if (boost::shared_ptr<KubernetesJobStatusWatcher> impl = weak.lock())
   {
      impl->onPodUpdate(podUpdate);
   }
}

void KubernetesJobStatusWatcher::onPodUpdate(const core::json::Object& podUpdate)
{
   numFailures_ = 0;
}

void KubernetesJobStatusWatcher::onErrorCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                                 const core::Error& error)
{
   if (boost::shared_ptr<KubernetesJobStatusWatcher> impl = weak.lock())
   {
      impl->onError(error);
   }
}

void KubernetesJobStatusWatcher::onError(const core::Error& error)
{
   // error occured - keep retrying to connect using an exponential back-off strategy
   LOG_ERROR(error);

   // cap the retry time at 30 seconds
   boost::posix_time::milliseconds retryTime((numFailures_ > 8) ? 30000 : ::pow(2, numFailures_) * 100);

   boost::shared_ptr<boost::asio::deadline_timer> pTimer =
         boost::make_shared<boost::asio::deadline_timer>(api_->ioService());
   pTimer->expires_from_now(retryTime);
   pTimer->async_wait(boost::bind(&KubernetesJobStatusWatcher::onRetryTimerCallback,
                                  boost::weak_ptr<KubernetesJobStatusWatcher>(shared_from_this()),
                                  pTimer,
                                  boost::asio::placeholders::error));
}

void KubernetesJobStatusWatcher::
onRetryTimerCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                     const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                     const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   if (boost::shared_ptr<KubernetesJobStatusWatcher> impl = weak.lock())
   {
      impl->onRetryTimer(pTimer);
   }
}

void KubernetesJobStatusWatcher::onRetryTimer(const boost::shared_ptr<boost::asio::deadline_timer>& pTimer)
{
   // it is possible (but extremely unlikely) that this can wrap around
   // in that case, the timer will simply expire sooner and restart the exponential back-off
   // as such, do not worry about overflow
   ++numFailures_;

   // attempt to reconnect to the api
   initialize();
}

} // namespace kubernetes
} // namespace impls
} // namespace spawner
} // namespace rstudio
