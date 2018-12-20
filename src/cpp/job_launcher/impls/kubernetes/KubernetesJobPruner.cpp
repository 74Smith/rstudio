/*
 * KubernetesJobPruner.cpp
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

#include "KubernetesJobPruner.hpp"

#include <core/SafeConvert.hpp>
#include <launcher/Util.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

KubernetesJobPruner::KubernetesJobPruner(boost::asio::io_service& ioService,
                                         const JobRepositoryPtr& jobRepository,
                                         const KubernetesApiPtr& kubernetesApi,
                                         const boost::posix_time::time_duration& jobExpirationTime,
                                         const boost::posix_time::time_duration& jobPruneCheckTime) :
   ioService_(ioService),
   jobRepository_(jobRepository),
   kubernetesApi_(kubernetesApi),
   jobExpirationTime_(jobExpirationTime),
   jobPruneCheckTime_(jobPruneCheckTime)
{

}

void KubernetesJobPruner::restartPruneTimer()
{
   pruneTimer_.reset(new boost::asio::deadline_timer(ioService_, jobPruneCheckTime_));
   pruneTimer_->async_wait(boost::bind(&KubernetesJobPruner::onPruneTimerCallback,
                                       boost::weak_ptr<KubernetesJobPruner>(shared_from_this()),
                                       boost::asio::placeholders::error));
}

void KubernetesJobPruner::onPruneTimerCallback(const boost::weak_ptr<KubernetesJobPruner>& instance,
                                               const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   // attempt to upgrade the weak pointer to a shared pointer
   // if that fails, the instance that requested the callback has been freed, so do nothing
   if (boost::shared_ptr<KubernetesJobPruner> impl = instance.lock())
   {
      impl->onPruneTimer();
   }
}

void KubernetesJobPruner::onPruneTimer()
{
   pruneExpiredJobs();
   restartPruneTimer();
}

void KubernetesJobPruner::onSingleJobPruneTimerCallback(const boost::weak_ptr<KubernetesJobPruner>& instance,
                                                        const boost::system::error_code& ec,
                                                        const boost::weak_ptr<Job>& pWeakJob,
                                                        const boost::shared_ptr<boost::asio::deadline_timer>& pruneTimer)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   if (boost::shared_ptr<KubernetesJobPruner> impl = instance.lock())
   {
      if (JobPtr pJob = pWeakJob.lock())
      {
         impl->onSingleJobPruneTimer(pJob);
      }
   }
}

bool KubernetesJobPruner::shouldPruneJob(const boost::unique_lock<rstudio_boost::mutex>& jobLock,
                                         const JobPtr& pJob)
{
   BOOST_ASSERT(jobLock.owns_lock());

   if (!Job::Status::isTerminal(pJob->status))
      return false;

   return ((boost::posix_time::second_clock::universal_time() - pJob->lastUpdateTime) > jobExpirationTime_);
}

void KubernetesJobPruner::onSingleJobPruneTimer(const JobPtr& pJob)
{
   if (shouldPruneJob(pJob->lock(), pJob))
   {
      pruneJob(pJob);
   }
   else
   {
      // expiration not reached yet - reschedule another timer
      scheduleJobPruning(pJob->lock(), pJob);
   }
}

void KubernetesJobPruner::pruneExpiredJobs()
{
   std::vector<JobPtr> jobs = jobRepository_->jobs("*");
   std::vector<JobPtr> pruneJobs ;

   // determine which jobs to prune
   for (const JobPtr& pJob : jobs)
   {
      // lock the job to ensure it is not updated while we are reading
      // its last update time
      boost::unique_lock<boost::mutex> jobLock = pJob->lock();

      if (shouldPruneJob(jobLock, pJob))
         pruneJobs.push_back(pJob);
   }

   LOG_INFO_MESSAGE("Pruning " + core::safe_convert::numberToString(pruneJobs.size()) + " jobs");

   // prune the expired jobs
   for (const JobPtr& pJob : pruneJobs)
   {
      pruneJob(pJob);
   }
}

void KubernetesJobPruner::pruneJob(const JobPtr& pJob)
{
   KubernetesJobPrunerPtr instance = shared_from_this();
   auto pruneError = [pJob](const core::Error& error)
   {
      LOG_ERROR_MESSAGE("Could not prune job: " + pJob->id);
      LOG_ERROR(error);
   };

   kubernetesApi_->fullyDeleteJob(pJob->id,
    [=]()
    {
       util::debugLog([&]() { return "Pruned job " + pJob->id; });
       instance->jobRepository_->removeJob(pJob);
    },
    pruneError);
}

void KubernetesJobPruner::scheduleJobPruning(const boost::unique_lock<boost::mutex>& jobLock,
                                             const JobPtr& pJob)
{
   BOOST_ASSERT(jobLock.owns_lock());

   // check to see how long the job has before it should be pruned
   boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
   boost::posix_time::ptime pruneTime = pJob->lastUpdateTime + jobExpirationTime_;

   if (now >= pruneTime)
   {
      pruneJob(pJob);
      return;
   }

   boost::posix_time::time_duration delta = pruneTime - now;

   // schedule a timer to prune the job when it's time
   boost::shared_ptr<boost::asio::deadline_timer> pruneTimer(new boost::asio::deadline_timer(ioService_, delta));
   pruneTimer->async_wait(boost::bind(&KubernetesJobPruner::onSingleJobPruneTimerCallback,
                                      boost::weak_ptr<KubernetesJobPruner>(shared_from_this()),
                                      boost::asio::placeholders::error,
                                      boost::weak_ptr<Job>(pJob),
                                      pruneTimer));
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
