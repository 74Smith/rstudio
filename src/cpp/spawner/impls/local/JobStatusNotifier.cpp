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

#include "JobStatusNotifier.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

JobStatusNotifier::SubscriptionHandle::~SubscriptionHandle()
{
   if (jobId_.empty())
   {
      // remove the "subscribe all" subscription
      parent_.subscribeAllSignal_.disconnect(connection_);
   }
   else
   {
      boost::unique_lock<boost::mutex> lock(parent_.mutex_);

      // find the job id in the list of subscriptions
      JobSignalMap::iterator iter = parent_.jobSignalMap_.find(jobId_);
      if (iter == parent_.jobSignalMap_.end())
         return;

      // remove the "subscribe to job" subscription
      JobStatusSignal& signal = iter->second;
      signal.disconnect(connection_);

      if (signal.empty())
      {
         // no more connections to the signal - remove the entry from the map
         parent_.jobSignalMap_.erase(iter);
      }
   }
}

JobStatusNotifier& JobStatusNotifier::me()
{
   return const_cast<JobStatusNotifier&>(*this);
}

boost::shared_ptr<JobStatusNotifier::SubscriptionHandle>
JobStatusNotifier::subscribeToAll(const JobStatusNotificationFunc& func)
{
   boost::signals2::connection con = subscribeAllSignal_.connect(func);

   boost::shared_ptr<JobStatusNotifier::SubscriptionHandle> handle(
            new JobStatusNotifier::SubscriptionHandle(me(), std::string(), con));

   return handle;
}

boost::shared_ptr<JobStatusNotifier::SubscriptionHandle>
JobStatusNotifier::subscribeToJob(const std::string& jobId, const JobStatusNotificationFunc& func)
{
   boost::unique_lock<boost::mutex> lock(mutex_);

   boost::signals2::connection con;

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

   boost::shared_ptr<JobStatusNotifier::SubscriptionHandle> handle(
            new JobStatusNotifier::SubscriptionHandle(me(), std::string(), con));

   return handle;
}

void JobStatusNotifier::updateJobStatus(JobPtr job, const char* jobStatus)
{
   boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
   std::string jobId;

   // acquire access to the job lock to ensure we can access its fields exclusively
   boost::unique_lock<boost::mutex> jobLock = job->lock();

   // if this status is old, do nothing
   if (job->lastUpdateTime > now)
      return;

   // update job fields
   job->lastUpdateTime = now;
   job->status = jobStatus;

   // copy job id for signal lookup
   jobId = job->id;

   // release job mutex so others can modify it
   jobLock.unlock();

   // notify all "subscribe all" listeners
   subscribeAllSignal_(job);

   // get signal for this job
   boost::unique_lock<boost::mutex> lock(mutex_);
   JobSignalMap::iterator iter = jobSignalMap_.find(jobId);
   if (iter == jobSignalMap_.end())
      return;
   lock.unlock();
   JobStatusSignal& signal = iter->second;

   // notify all listeners for this job
   signal(job);
}


} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio
