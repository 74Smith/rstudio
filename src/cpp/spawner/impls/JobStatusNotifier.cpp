/*
 * JobStatusNotifier.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#include <impls/JobStatusNotifier.hpp>

namespace rstudio {
namespace spawner {
namespace impls {

JobStatusNotifier::Subscription::~Subscription()
{
   // attempt to lock the instance to prevent its desruction
   // if it is already dead, then do nothing
   if (boost::shared_ptr<JobStatusNotifier> parent = parent_.lock())
   {
      if (jobId_.empty())
      {
         // remove the "subscribe all" subscription
         parent->subscribeAllSignal_.disconnect(connection_);
      }
      else
      {
         boost::unique_lock<boost::mutex> lock(parent->mutex_);

         // find the signal belonging to the job in the map of subscriptions
         JobSignalMap::iterator iter = parent->jobSignalMap_.find(jobId_);
         if (iter == parent->jobSignalMap_.end())
            return;

         // remove the "subscribe to job" subscription
         JobStatusSignal& signal = iter->second;
         signal.disconnect(connection_);

         if (signal.empty())
         {
            // no more connections to the signal - remove the entry from the map
            parent->jobSignalMap_.erase(iter);
         }
      }
   }
}

boost::shared_ptr<JobStatusNotifier::Subscription>
JobStatusNotifier::subscribeToAll(const JobStatusNotificationFunc& func)
{
   boost::signals2::connection con = subscribeAllSignal_.connect(func);

   JobStatusNotifier::SubscriptionHandle handle(
            new JobStatusNotifier::Subscription(me(), std::string(), con));

   return handle;
}

JobStatusNotifier::SubscriptionHandle
JobStatusNotifier::subscribeToJob(const std::string& jobId, const JobStatusNotificationFunc& func)
{
   boost::signals2::connection con;

   boost::unique_lock<boost::mutex> lock(mutex_);

   // check to see if an entry/signal already exists for this job
   JobSignalMap::iterator iter = jobSignalMap_.find(jobId);
   if (iter == jobSignalMap_.end())
   {
      // no entry exists - create a new one
      auto pair = jobSignalMap_.insert(std::make_pair(jobId, JobStatusSignal()));
      if (pair.second)
      {
         // should always be true since we are locked
         // we do the if check just for absolute safety - better one subscriber
         // misses notifications than for the process to crash
         con = pair.first->second.connect(func);
      }
   }
   else
   {
      // entry exists - add callback to the existing signal
      JobStatusSignal& signal = iter->second;
      con = signal.connect(func);
   }

   JobStatusNotifier::SubscriptionHandle handle(
            new JobStatusNotifier::Subscription(me(), std::string(), con));

   return handle;
}

void JobStatusNotifier::updateJobStatus(boost::unique_lock<boost::mutex>& jobLock,
                                        JobPtr job, const char* jobStatus,
                                        bool persist, boost::posix_time::ptime invocationTime)
{
   BOOST_ASSERT(jobLock.owns_lock());

   std::string jobId;

   // if this status is old, do nothing
   if (job->lastUpdateTime > invocationTime && job->lastUpdateTime != boost::posix_time::not_a_date_time)
      return;

   // update job fields
   job->lastUpdateTime = invocationTime;
   std::string previousStatus = job->status;
   job->status = jobStatus;

   if (persist && persistenceFunc_)
      persistenceFunc_(jobLock, job);

   // only notify if the status has changed
   if (previousStatus != jobStatus)
   {
      // copy job id for signal lookup
      jobId = job->id;

      // release job mutex so listeners can modify/read the job safely
      jobLock.unlock();

      // notify all "subscribe all" listeners
      subscribeAllSignal_(job);

      // get signal for this job
      boost::unique_lock<boost::mutex> lock(mutex_);
      JobSignalMap::iterator iter = jobSignalMap_.find(jobId);
      lock.unlock();
      if (iter == jobSignalMap_.end())
      {
         // re-acquire the job lock before exiting so the lock is still held once control
         // returns to the caller
         jobLock.lock();
         return;
      }
      JobStatusSignal& signal = iter->second;

      // notify all listeners for this job
      signal(job);

      jobLock.lock();
   }
}

} // namespace impls
} // namespace spawner
} // namespace rstudio
