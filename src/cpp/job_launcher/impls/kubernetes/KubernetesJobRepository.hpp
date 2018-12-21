/*
 * KubernetesJobRepository.hpp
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

#ifndef RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_JOB_REPOSITORY_HPP
#define RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_JOB_REPOSITORY_HPP

#include <map>
#include <set>

#include <impls/JobRepository.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

class KubernetesJobRepository : public JobRepository
{
public:
   void addJobPod(const JobPtr& pJob,
                  const std::string& podName);

   JobPtr getJobByPod(const std::string& podName);

   uint_least64_t getLastEventId(const JobPtr& pJob);
   void setLastEventId(const JobPtr& pJob,
                       uint_least64_t id);

   uint_least64_t getLastPodUpdateId(const JobPtr& pJob);
   void setLastPodUpdateId(const JobPtr& pJob,
                           uint_least64_t id);

   uint_least64_t getLastServiceUpdateId(const JobPtr& pJob);
   void setLastServiceUpdateId(const JobPtr& pJob,
                               uint_least64_t id);

   virtual void removeJob(JobPtr pJob);

private:
   typedef std::map<std::string, uint_least64_t> IdMap;
   typedef IdMap::value_type::second_type IdType;
   IdType getWatchId(const JobPtr& pJob,
                     IdMap& map);
   void setWatchId(const JobPtr& pJob,
                   IdMap& map,
                   IdType id);

   std::map<std::string, JobPtr> podJobs_;
   std::map<JobPtr, std::set<std::string> > jobPods_;

   IdMap eventIds_;
   IdMap podUpdateIds_;
   IdMap serviceUpdateIds_;
};

typedef boost::shared_ptr<KubernetesJobRepository> KubernetesJobRepositoryPtr;

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_JOB_REPOSITORY_HPP
