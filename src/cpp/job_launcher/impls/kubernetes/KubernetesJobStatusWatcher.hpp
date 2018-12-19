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
#include "KubernetesJobRepository.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

namespace json = core::rapid_json;

class KubernetesJobStatusWatcher : public boost::enable_shared_from_this<KubernetesJobStatusWatcher>
{
public:
   KubernetesJobStatusWatcher(const KubernetesJobRepositoryPtr& jobRepository,
                              const KubernetesApiPtr& api,
                              const JobStatusNotifierPtr& notifier,
                              unsigned int watchTimeoutSeconds);

   core::Error initialize();

private:
   enum class WatchType
   {
      PodWatch,
      EventWatch,
      ServiceWatch
   };
   typedef boost::shared_ptr<KubernetesJobStatusWatcher> SharedThis;

   KubernetesJobRepositoryPtr jobRepository_;
   KubernetesApiPtr api_;
   JobStatusNotifierPtr notifier_;
   unsigned int watchTimeoutSeconds_;
   unsigned int podWatchFailures_;
   unsigned int eventWatchFailures_;
   unsigned int serviceWatchFailures_;
   KubernetesApi::StreamHandle podStreamHandle_;
   KubernetesApi::StreamHandle eventStreamHandle_;
   KubernetesApi::StreamHandle serviceStreamHandle_;
   boost::mutex mutex_;

   void initPodWatch();
   void initEventWatch();
   void initServiceWatch();

   static std::string watchTypeToStr(WatchType type);

   static void onPodUpdateCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                   const json::Object& podUpdate);
   void onPodUpdate(const json::Object& podUpdate);

   static void onEventCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                               const json::Object& event);
   void onEvent(const json::Object& event);

   static void onServiceUpdateCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                       const json::Object& serviceUpdate);
   void onServiceUpdate(const json::Object& serviceUpdate);

   static void onErrorCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                               const core::Error& error,
                               WatchType type);
   void onError(const core::Error& error,
                WatchType type);

   static void onRetryTimerCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                    const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                                    const boost::system::error_code& ec,
                                    WatchType type);
   void onRetryTimer(const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                     WatchType type);
};

typedef boost::shared_ptr<KubernetesJobStatusWatcher> KubernetesJobStatusWatcherPtr;

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_JOB_STATUS_WATCHER_HPP
