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

#define kJobPods   "pods"
#define kEventId   "eventid"
#define kPodId     "podid"
#define kServiceId "serviceid"

void KubernetesJobRepository::addJobPod(const boost::unique_lock<boost::mutex>& jobLock,
                                        const JobPtr& pJob,
                                        const std::string& podName)
{
   BOOST_ASSERT(jobLock.owns_lock());

   boost::unique_lock<boost::shared_mutex> writeLock(jobsMutex_);

   podJobs_[podName] = pJob;

   auto iter = pJob->miscData.find(kJobPods);
   if (iter == pJob->miscData.end())
   {
      pJob->miscData[kJobPods] = std::set<std::string>{podName};
   }
   else
   {
      boost::any_cast<std::set<std::string>&>(iter->second).insert(podName);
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
                                                                    const std::string& idKey)
{
   auto iter = pJob->miscData.find(idKey);
   if (iter != pJob->miscData.end())
      return boost::any_cast<IdType>(iter->second);

   pJob->miscData[idKey] = 0;
   return 0;
}

void KubernetesJobRepository::setWatchId(const JobPtr& pJob,
                                         const std::string& idKey,
                                         IdType id)
{
   pJob->miscData[idKey] = id;
}

uint_least64_t KubernetesJobRepository::getLastEventId(const boost::unique_lock<boost::mutex>& jobLock,
                                                       const JobPtr& pJob)
{
   BOOST_ASSERT(jobLock.owns_lock());
   return getWatchId(pJob, kEventId);
}

void KubernetesJobRepository::setLastEventId(const boost::unique_lock<boost::mutex>& jobLock,
                                             const JobPtr& pJob,
                                             uint_least64_t id)
{
   BOOST_ASSERT(jobLock.owns_lock());
   setWatchId(pJob, kEventId, id);
}

uint_least64_t KubernetesJobRepository::getLastPodUpdateId(const boost::unique_lock<boost::mutex>& jobLock,
                                                           const JobPtr& pJob)
{
   BOOST_ASSERT(jobLock.owns_lock());
   return getWatchId(pJob, kPodId);
}

void KubernetesJobRepository::setLastPodUpdateId(const boost::unique_lock<boost::mutex>& jobLock,
                                                 const JobPtr& pJob,
                                                 uint_least64_t id)
{
   BOOST_ASSERT(jobLock.owns_lock());
   setWatchId(pJob, kPodId, id);
}

uint_least64_t KubernetesJobRepository::getLastServiceUpdateId(const boost::unique_lock<boost::mutex>& jobLock,
                                                               const JobPtr& pJob)
{
   BOOST_ASSERT(jobLock.owns_lock());
   return getWatchId(pJob, kServiceId);
}

void KubernetesJobRepository::setLastServiceUpdateId(const boost::unique_lock<boost::mutex>& jobLock,
                                                     const JobPtr& pJob,
                                                     uint_least64_t id)
{
   BOOST_ASSERT(jobLock.owns_lock());
   setWatchId(pJob, kServiceId, id);
}

void KubernetesJobRepository::removeJob(JobPtr pJob)
{
   // call base class to remove actual job object
   JobRepository::removeJob(pJob);

   boost::unique_lock<boost::shared_mutex> writeLock(jobsMutex_);

   // remove all the extra information we are tracking for this particular job

   // erase all pods that are no longer pointing to existing jobs
   auto iter = pJob->miscData.find(kJobPods);
   if (iter != pJob->miscData.end())
   {
      boost::unique_lock<boost::mutex> jobLock = pJob->lock();

      const std::set<std::string>& pods = boost::any_cast<const std::set<std::string>&>(iter->second);
      for (const std::string& pod : pods)
      {
         podJobs_.erase(pod);
      }
   }
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
