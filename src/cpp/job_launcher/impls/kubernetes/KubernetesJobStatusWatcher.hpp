/*
 * KubernetesJobStatusWatcher.hpp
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

#ifndef RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_JOB_STATUS_WATCHER_HPP
#define RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_JOB_STATUS_WATCHER_HPP

#include <impls/JobStatusNotifier.hpp>
#include <impls/JobRepository.hpp>

#include "KubernetesApi.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

namespace json = core::rapid_json;

class KubernetesJobStatusWatcher : public boost::enable_shared_from_this<KubernetesJobStatusWatcher>
{
public:
   KubernetesJobStatusWatcher(const JobRepositoryPtr& jobRepository,
                              const KubernetesApiPtr& api,
                              const JobStatusNotifierPtr& notifier,
                              unsigned int podWatchTimeoutSeconds);

   core::Error initialize();


private:
   typedef boost::shared_ptr<KubernetesJobStatusWatcher> SharedThis;

   JobRepositoryPtr jobRepository_;
   KubernetesApiPtr api_;
   JobStatusNotifierPtr notifier_;
   unsigned int podWatchTimeoutSeconds_;
   unsigned int numFailures_;
   KubernetesApi::StreamHandle streamHandle_;

   static void onPodUpdateCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                   const json::Object& podUpdate);
   void onPodUpdate(const json::Object& podUpdate);

   static void onErrorCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                               const core::Error& error);
   void onError(const core::Error& error);

   static void onRetryTimerCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                    const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                                    const boost::system::error_code& ec);
   void onRetryTimer(const boost::shared_ptr<boost::asio::deadline_timer>& pTimer);
};

typedef boost::shared_ptr<KubernetesJobStatusWatcher> KubernetesJobStatusWatcherPtr;

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_JOB_STATUS_WATCHER_HPP
