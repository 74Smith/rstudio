/*
 * KubernetesJobStatusWatcher.hpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#include <impls/JobPruner.hpp>
#include <impls/JobRepository.hpp>
#include <impls/JobStatusNotifier.hpp>

#include "KubernetesApi.hpp"
#include "KubernetesJobRepository.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

class KubernetesJobStatusWatcher : public boost::enable_shared_from_this<KubernetesJobStatusWatcher>
{
public:
   KubernetesJobStatusWatcher(const KubernetesJobRepositoryPtr& jobRepository,
                              const KubernetesApiPtr& api,
                              const JobStatusNotifierPtr& notifier,
                              const JobPrunerPtr& jobPruner,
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
   JobPrunerPtr jobPruner_;

   unsigned int watchTimeoutSeconds_;

   std::atomic_uint_fast32_t podWatchFailures_;
   std::atomic_uint_fast32_t eventWatchFailures_;
   std::atomic_uint_fast32_t serviceWatchFailures_;
   std::atomic_uint_fast64_t watchId_;

   std::atomic_bool podWatchSyncError_;
   std::atomic_bool eventWatchSyncError_;
   std::atomic_bool serviceWatchSyncError_;

   boost::mutex mutex_;

   std::string lastPodVersion_;
   std::string lastEventVersion_;
   std::string lastServiceVersion_;

   KubernetesApi::StreamHandle podStreamHandle_;
   KubernetesApi::StreamHandle eventStreamHandle_;
   KubernetesApi::StreamHandle serviceStreamHandle_;

   // get a unique ID for the watch payload
   // used to discard stale payloads that should not be processed
   //
   // due to the use of multithreading and the fact that job cache misses
   // requeue the watch to be processed at a later time on the thread pool,
   // it is possible that watches can be processed out of order
   //
   // this id is used to check if a newer watch has been processed for a particular job
   // and if so, the watch object is simply discarded
   //
   // an unsigned 64+ bit integer is used because it is impossible to overflow
   // (would take many thousands of years)
   uint_least64_t nextWatchId();

   void initPodWatch();
   void initEventWatch();
   void initServiceWatch();

   static std::string watchTypeToStr(WatchType type);

   static void onPodUpdateCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                   const core::json::Object& podUpdate);
   void onPodUpdate(const core::json::Object& podUpdate,
                    uint_least64_t watchId);

   static void onEventCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                               const core::json::Object& event);
   void onEvent(const core::json::Object& event,
                uint_least64_t watchId);

   static void onServiceUpdateCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                       const core::json::Object& serviceUpdate);
   void onServiceUpdate(const core::json::Object& serviceUpdate,
                        uint_least64_t watchId);

   static void onErrorCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                               const core::Error& error,
                               WatchType type);
   void onError(const core::Error& error,
                WatchType type,
                bool clearVersion,
                bool logError);

   static void onRetryTimerCallback(const boost::weak_ptr<KubernetesJobStatusWatcher>& weak,
                                    const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                                    const boost::system::error_code& ec,
                                    WatchType type);
   void onRetryTimer(const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                     WatchType type);

   void updateJobStatus(boost::unique_lock<boost::mutex>& jobLock,
                        const JobPtr& pJob,
                        const std::string& status,
                        const std::string& statusMessage,
                        const boost::posix_time::ptime& updateTime);

   void setResourceVersion(const std::string& resourceVersion,
                           std::string& versionToSet);

   void setResourceVersion(const core::json::Object& metadata,
                           std::string& versionToSet);

   void clearResourceVersion(std::string& versionToClear);

   bool handleWatchError(const core::json::Object& watchObj, WatchType watchType);
};

typedef boost::shared_ptr<KubernetesJobStatusWatcher> KubernetesJobStatusWatcherPtr;

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_JOB_STATUS_WATCHER_HPP
