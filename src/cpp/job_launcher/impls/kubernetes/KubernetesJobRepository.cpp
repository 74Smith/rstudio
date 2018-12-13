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
}

JobPtr KubernetesJobRepository::getJobByPod(const std::string& podName)
{
   boost::shared_lock<boost::shared_mutex> readLock(jobsMutex_);

   auto iter = podJobs_.find(podName);
   if (iter == podJobs_.end())
      return JobPtr();

   return iter->second;
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
