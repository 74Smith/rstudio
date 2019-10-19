/*
 * JobPruner.cpp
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

#include <impls/JobPruner.hpp>

#include <shared_core/SafeConvert.hpp>
#include <launcher/Util.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

JobPruner::JobPruner(boost::asio::io_service& ioService,
                     const JobRepositoryPtr& jobRepository,
                     const boost::posix_time::time_duration& jobExpirationTime,
                     const boost::posix_time::time_duration& jobPruneCheckTime,
                     const PruneHandler& pruneHandler) :
   ioService_(ioService),
   jobRepository_(jobRepository),
   pruneHandler_(pruneHandler),
   jobExpirationTime_(jobExpirationTime),
   jobPruneCheckTime_(jobPruneCheckTime)
{

}

void JobPruner::restartPruneTimer()
{
   pruneTimer_.reset(new boost::asio::deadline_timer(ioService_, jobPruneCheckTime_));
   pruneTimer_->async_wait(boost::bind(&JobPruner::onPruneTimerCallback,
                                       boost::weak_ptr<JobPruner>(shared_from_this()),
                                       boost::asio::placeholders::error));
}

void JobPruner::onPruneTimerCallback(const boost::weak_ptr<JobPruner>& instance,
                                     const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   // attempt to upgrade the weak pointer to a shared pointer
   // if that fails, the instance that requested the callback has been freed, so do nothing
   if (SharedThis impl = instance.lock())
   {
      impl->onPruneTimer();
   }
}

void JobPruner::onPruneTimer()
{
   pruneExpiredJobs();
   restartPruneTimer();
}

void JobPruner::onSingleJobPruneTimerCallback(const boost::weak_ptr<JobPruner>& instance,
                                              const boost::system::error_code& ec,
                                              const boost::weak_ptr<Job>& pWeakJob,
                                              const boost::shared_ptr<boost::asio::deadline_timer>& pruneTimer)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   if (SharedThis impl = instance.lock())
   {
      if (JobPtr pJob = pWeakJob.lock())
      {
         impl->onSingleJobPruneTimer(pJob);
      }
   }
}

bool JobPruner::shouldPruneJob(const boost::unique_lock<rstudio_boost::mutex>& jobLock,
                               const JobPtr& pJob)
{
   BOOST_ASSERT(jobLock.owns_lock());

   if (!Job::Status::isTerminal(pJob->status))
      return false;

   return ((boost::posix_time::second_clock::universal_time() - pJob->lastUpdateTime) > jobExpirationTime_);
}

void JobPruner::onSingleJobPruneTimer(const JobPtr& pJob)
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

void JobPruner::pruneExpiredJobs()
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

void JobPruner::pruneJob(const JobPtr& pJob)
{
   auto pruneError = [pJob](const core::Error& error)
   {
      LOG_ERROR_MESSAGE("Could not prune job: " + pJob->id);
      LOG_ERROR(error);
   };

   JobPrunerPtr instance = shared_from_this();
   pruneHandler_(pJob,
    [instance, pJob]()
    {
       util::debugLog([&]() { return "Pruned job " + pJob->id; });
       instance->jobRepository_->removeJob(pJob);
    },
    pruneError);
}

void JobPruner::scheduleJobPruning(const boost::unique_lock<boost::mutex>& jobLock,
                                   const JobPtr& pJob)
{
   BOOST_ASSERT(jobLock.owns_lock());

   // check to see how long the job has before it should be pruned
   boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
   boost::posix_time::ptime pruneTime = pJob->lastUpdateTime + jobExpirationTime_;

   if (now >= pruneTime)
   {
      // We can't call pruneJob directly since the job lock must not be held when it's called so
      // that the prune handler can acquire the lock.
      SharedThis instance = shared_from_this();
      ioService_.post([instance, pJob]() { instance->pruneJob(pJob); });
      return;
   }

   boost::posix_time::time_duration delta = pruneTime - now;

   // schedule a timer to prune the job when it's time
   boost::shared_ptr<boost::asio::deadline_timer> pruneTimer(new boost::asio::deadline_timer(ioService_, delta));
   pruneTimer->async_wait(boost::bind(&JobPruner::onSingleJobPruneTimerCallback,
                                      boost::weak_ptr<JobPruner>(shared_from_this()),
                                      boost::asio::placeholders::error,
                                      boost::weak_ptr<Job>(pJob),
                                      pruneTimer));
}

} // namespace impls
} // namespace job_launcher
} // namespace rstudio
