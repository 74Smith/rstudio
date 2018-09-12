/*
 * JobRepository.cpp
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

#include <impls/JobRepository.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

JobPtr JobRepository::getJobById(const std::string& jobId,
                                 const std::string& username) const
{
   JobPtr outJob;

   boost::shared_lock<boost::shared_mutex> readLock(jobsMutex_);

   auto iter = jobs_.find(jobId);
   if (iter == jobs_.end())
      return outJob;

   const JobPtr& pJob = iter->second;

   if (authUserForJob(username, pJob))
      outJob = pJob;

   return outJob;
}

bool JobRepository::insertJob(JobPtr job)
{
   boost::unique_lock<boost::shared_mutex> writeLock(jobsMutex_);

   auto result  = jobs_.insert({job->id, job});
   return result.second;
}

std::vector<JobPtr> JobRepository::jobs(const std::string& username) const
{
   std::vector<JobPtr> jobs;

   boost::shared_lock<boost::shared_mutex> readLock(jobsMutex_);

   for (const std::pair<std::string, JobPtr>& pair : jobs_)
   {
      const JobPtr& pJob = pair.second;

      if (authUserForJob(username, pJob))
         jobs.push_back(pair.second);
   }

   return jobs;
}

void JobRepository::removeJob(JobPtr job)
{
   boost::unique_lock<boost::shared_mutex> writeLock(jobsMutex_);
   jobs_.erase(job->id);
}

size_t JobRepository::numJobs() const
{
   boost::shared_lock<boost::shared_mutex> readLock(jobsMutex_);

   return jobs_.size();
}

bool JobRepository::authUserForJob(const std::string& username,
                                   const JobPtr& pJob) const
{
   return pJob && pJob->userCanAccess(username);
}

} // namespace impls
} // namespace job_launcher
} // namespace rstudio
