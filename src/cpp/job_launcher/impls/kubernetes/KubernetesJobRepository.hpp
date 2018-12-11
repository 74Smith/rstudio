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

private:
   std::map<std::string, JobPtr> podJobs_;
};

typedef boost::shared_ptr<KubernetesJobRepository> KubernetesJobRepositoryPtr;

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_JOB_REPOSITORY_HPP
