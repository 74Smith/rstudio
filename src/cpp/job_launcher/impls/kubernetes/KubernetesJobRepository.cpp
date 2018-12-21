/*
 * KubernetesJobRepository.cpp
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

#include "KubernetesJobRepository.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

void KubernetesJobRepository::addJobPod(const JobPtr& pJob,
                                        const std::string& podName)
{
   boost::unique_lock<boost::shared_mutex> writeLock(jobsMutex_);

   podJobs_[podName] = pJob;

   auto iter = jobPods_.find(pJob);
   if (iter == jobPods_.end())
   {
      jobPods_[pJob] = std::set<std::string>{podName};
   }
   else
   {
      iter->second.insert(podName);
   }
}

JobPtr KubernetesJobRepository::getJobByPod(const std::string& podName)
{
   boost::shared_lock<boost::shared_mutex> readLock(jobsMutex_);

   auto iter = podJobs_.find(podName);
   if (iter == podJobs_.end())
      return JobPtr();

   return iter->second;
}

KubernetesJobRepository::IdType KubernetesJobRepository::getWatchId(const JobPtr& pJob,
                                                                    IdMap& map)
{
   boost::upgrade_lock<boost::shared_mutex> upgradeLock(jobsMutex_);

   auto iter = map.find(pJob->id);
   if (iter != map.end())
      return iter->second;

   boost::upgrade_to_unique_lock<boost::shared_mutex> uniqueLock(upgradeLock);

   map.insert({pJob->id, 0});
   return 0;
}

void KubernetesJobRepository::setWatchId(const JobPtr& pJob,
                                         IdMap& map,
                                         IdType id)
{
   boost::unique_lock<boost::shared_mutex> writeLock(jobsMutex_);

   map[pJob->id] = id;
}

uint_least64_t KubernetesJobRepository::getLastEventId(const JobPtr& pJob)
{
   return getWatchId(pJob, eventIds_);
}

void KubernetesJobRepository::setLastEventId(const JobPtr& pJob,
                                             uint_least64_t id)
{
   setWatchId(pJob, eventIds_, id);
}

uint_least64_t KubernetesJobRepository::getLastPodUpdateId(const JobPtr& pJob)
{
   return getWatchId(pJob, podUpdateIds_);
}

void KubernetesJobRepository::setLastPodUpdateId(const JobPtr& pJob,
                                                 uint_least64_t id)
{
   setWatchId(pJob, podUpdateIds_, id);
}

uint_least64_t KubernetesJobRepository::getLastServiceUpdateId(const JobPtr& pJob)
{
   return getWatchId(pJob, serviceUpdateIds_);
}

void KubernetesJobRepository::setLastServiceUpdateId(const JobPtr& pJob,
                                                     uint_least64_t id)
{
   setWatchId(pJob, serviceUpdateIds_, id);
}

void KubernetesJobRepository::removeJob(JobPtr pJob)
{
   // call base class to remove actual job object
   JobRepository::removeJob(pJob);

   boost::unique_lock<boost::shared_mutex> writeLock(jobsMutex_);

   // remove all the extra information we are tracking for this particular job

   // erase all pods that are no longer pointing to existing jobs
   auto iter = jobPods_.find(pJob);
   if (iter != jobPods_.end())
   {
      const std::set<std::string>& pods = iter->second;
      for (const std::string& pod : pods)
      {
         podJobs_.erase(pod);
      }

      jobPods_.erase(iter);
   }

   // erase all watch id entries
   eventIds_.erase(pJob->id);
   podUpdateIds_.erase(pJob->id);
   serviceUpdateIds_.erase(pJob->id);
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
