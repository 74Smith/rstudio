/*
 * KubernetesJobPruner.hpp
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

#ifndef RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_JOB_PRUNER_HPP
#define RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_JOB_PRUNER_HPP

#include <boost/asio.hpp>

#include "KubernetesApi.hpp"
#include "KubernetesJobRepository.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

class KubernetesJobPruner : public boost::enable_shared_from_this<KubernetesJobPruner>
{
public:
   KubernetesJobPruner(boost::asio::io_service& ioService,
                       const JobRepositoryPtr& jobRepository,
                       const KubernetesApiPtr& kubernetesApi,
                       const boost::posix_time::time_duration& jobExpirationTime,
                       const boost::posix_time::time_duration& jobPruneCheckTime);

   void pruneExpiredJobs();
   void restartPruneTimer();
   void scheduleJobPruning(const boost::unique_lock<boost::mutex>& jobLock,
                           const JobPtr& pJob);

private:
   static void onPruneTimerCallback(const boost::weak_ptr<KubernetesJobPruner>& instance,
                                    const boost::system::error_code& ec);
   static void onSingleJobPruneTimerCallback(const boost::weak_ptr<KubernetesJobPruner>& instance,
                                             const boost::system::error_code& ec,
                                             const boost::weak_ptr<Job>& pWeakJob,
                                             const boost::shared_ptr<boost::asio::deadline_timer>& pruneTimer);

   void onPruneTimer();
   void onSingleJobPruneTimer(const JobPtr& pJob);
   void pruneJob(const JobPtr& pJob);
   bool shouldPruneJob(const boost::unique_lock<rstudio_boost::mutex>& jobLock,
                       const JobPtr& pJob);

   boost::asio::io_service& ioService_;
   JobRepositoryPtr jobRepository_;
   KubernetesApiPtr kubernetesApi_;
   boost::posix_time::time_duration jobExpirationTime_;
   boost::posix_time::time_duration jobPruneCheckTime_;
   boost::shared_ptr<boost::asio::deadline_timer> pruneTimer_;
};

typedef boost::shared_ptr<KubernetesJobPruner> KubernetesJobPrunerPtr;

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_JOB_PRUNER_HPP
