/*
 * JobRepository.hpp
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

#ifndef RSTUDIO_LAUNCHER_IMPLS_JOB_REPOSITORY_HPP
#define RSTUDIO_LAUNCHER_IMPLS_JOB_REPOSITORY_HPP

#include <boost/thread.hpp>

#include <impls/Job.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

class JobRepository
{
public:
   JobRepository() {}
   virtual ~JobRepository() {}

   // returns empty ptr if no such job exists
   JobPtr getJobById(const std::string& jobId,
                     const std::string& username) const;

   // returns false if the job already exists in the repo
   bool insertJob(JobPtr job);

   std::vector<JobPtr> jobs(const std::string& username) const;

   size_t numJobs() const;

   virtual void removeJob(JobPtr job);

protected:
   // mutex is mutable because we have some const operations that acquire the lock in shared mode
   // this technically means the mutex is not const, but we deem this an acceptable semantic
   mutable boost::shared_mutex jobsMutex_;

   typedef std::map<std::string, JobPtr> JobMap;
   JobMap jobs_;

   bool authUserForJob(const std::string& username,
                       const JobPtr& pJob) const;
};

typedef boost::shared_ptr<JobRepository> JobRepositoryPtr;

} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // RSTUDIO_LAUNCHER_IMPLS_JOB_REPOSITORY_HPP
