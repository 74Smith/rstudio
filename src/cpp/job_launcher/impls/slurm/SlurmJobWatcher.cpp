/*
* SlurmJobWatcher.cpp
*
* Copyright (C) 2021 by RStudio, PBC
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

#include "SlurmJobWatcher.hpp"

#include "SlurmObjectHelpers.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

SlurmJobWatcher::SlurmJobWatcher(const SlurmTimeZonePtr& slurmTz,
                                 const SlurmApiPtr& slurmApi,
                                 const JobRepositoryPtr& jobRepository,
                                 const JobStatusNotifierPtr& notifier,
                                 const JobPrunerPtr& jobPruner) :
   slurmTz_(slurmTz),
   slurmApi_(slurmApi),
   jobRepository_(jobRepository),
   notifier_(notifier),
   jobPruner_(jobPruner),
   cancelStreamFlag_(new bool(false)),
   mutex_(new boost::mutex())

{
}

SlurmJobWatcher::~SlurmJobWatcher()
{
   try
   {
      boost::unique_lock<boost::mutex> lock(*mutex_);
      *cancelStreamFlag_ = true;
   }
   catch (...)
   {
      try
      {
         LOG_ERROR_MESSAGE("Failed to cancel job stream: unable to acquire the lock.");
      }
      catch (...)
      {
         // Couldn't log, swallow the error.
      }
   }
}

Error SlurmJobWatcher::initialize()
{
   SharedThis instance = shared_from_this();

   GetJobHandler onGetJob = [=](const JobDesc& job, Error error)
   {
      if (error)
      {
         LOG_ERROR_MESSAGE("Unable to add job to repository: an error occured while retrieving the job.");
         LOG_ERROR(error);
      }
      else if (!job.empty())
      {
         JobPtr existingJob = instance->jobRepository_->getJobById(job.find(JobField::Id)->second, "*");
         instance->updateJob(job, existingJob);
      }
   };

   GetJobsHandler onJobsChunk = [=] (const JobList& summaries, Error error)
   {
      if (!error)
      {
         // If there was no error, add or update each job.
         for (auto summary: summaries)
         {
            JobPtr existingJob = instance->jobRepository_->getJobById(
               summary.first,
               "*");

            // No existing job means we need to get the full job description.
            // No name means the name (or some other field) was truncated and we need to get the
            // detailed job description.
            // A failure to update the job means we need to get the full job description.
            if (!existingJob ||
                (summary.second.find(JobField::Name) == summary.second.end()) ||
                !instance->updateJob(summary.second, existingJob))
            {
               error = instance->slurmApi_->getJob(summary.first, "*", onGetJob);
               if (error)
                  LOG_ERROR(error);
            }

         }
      }
   };


   return slurmApi_->streamJobs("*", onJobsChunk, cancelStreamFlag_, mutex_);
}

bool SlurmJobWatcher::updateJob(const JobDesc& job, JobPtr pExistingJob)
{
   // We don't currently have the job, so update
   if (!pExistingJob)
   {
      // We shouldn't be here without a detailed description. ExitCode is a field that is only
      // found on detailed job descriptions.
      BOOST_ASSERT(job.find(JobField::ExitCode) != job.end());

      JobPtr pJob;
      Error error = slurmJobToJob(job, slurmTz_, &pJob);
      if (error)
      {
         LOG_ERROR_MESSAGE("Unable to add job to repository: failed to parse job.");
         LOG_ERROR(error);
      }
      // Don't re-add a job that's expired since it will bog down the system.
      else if (!jobPruner_->shouldPruneJob(pJob->lock(), pJob))
      {
         if (!jobRepository_->insertJob(pJob))
         {
            LOG_ERROR_MESSAGE("Unable to add job to repository.");
         }
      }
   }
   else
   {
      boost::unique_lock<boost::mutex> jobLock = pExistingJob->lock();
      std::string status, statusMessage;
      Error error = JobState::toJobStatus(job, &status, &statusMessage);
      if (error)
      {
         LOG_ERROR_MESSAGE("Failed to get job status for job " + pExistingJob->id);
         LOG_ERROR(error);
         return false;
      }

      // Don't fail for job metadata, just make a note and move on.
      error = updateJobMetadata(job, pExistingJob);
      if (error)
      {
         LOG_ERROR_MESSAGE("Failed to parse metadata for job " + pExistingJob->id);
         LOG_ERROR(error);
      }

      boost::posix_time::ptime lastUpdateTime;
      error = getLastUpdateTime(job, status, slurmTz_, &lastUpdateTime);
      if (error)
      {
         LOG_ERROR_MESSAGE("Failed to get last update time for job " + pExistingJob->id);
         LOG_ERROR(error);
         return false;
      }

      // If the job is newly terminal we need the detailed job description to get the exit code.
      bool isTerminal = Job::Status::isTerminal(status);
      if (isTerminal &&
          !Job::Status::isTerminal(pExistingJob->status))
      {
         boost::optional<int> exitCode, signal;
         parseExitCode(job.find(JobField::ExitCode)->second, &exitCode, &signal);

         // We're in a failed job state with a non-zero exit code so we need to determine if the job
         // actually failed (i.e. received a signal) or just finished (i.e. non-zero exit code), so
         // we may need to get the detailed job description
         if ((status == Job::Status::Failed) && (exitCode != 0) && !signal)
            return false;

         // Set the exit code.
         // For signals, we add 128 to provide a bash-style exit code as this is a fairly
         // common convention.
         pExistingJob->exitCode = (signal && (*signal != 0)) ? 128 + *signal : exitCode;

         // Even if slurm tells us nothing has updated recently, this is the first time we're seeing
         // the job exit status, so update the lastUpdateTime to have the changes pushed to the stream.
         if (pExistingJob->lastUpdateTime > lastUpdateTime)
            lastUpdateTime = boost::posix_time::microsec_clock::universal_time();
      }

      const std::string& nodeList = job.find(JobField::NodeList)->second;
      if (!nodeList.empty())
      {
         if (pExistingJob->host != nodeList)
         {
            pExistingJob->host = nodeList;
            if (pExistingJob->lastUpdateTime > lastUpdateTime)
               lastUpdateTime = boost::posix_time::microsec_clock::universal_time();
         }
      }

      notifier_->updateJobStatus(jobLock,
                                 pExistingJob,
                                 status,
                                 statusMessage,
                                 lastUpdateTime);

      // Schedule pruning if the job has finished so load balanced plugins don't get out of sync.
      if (isTerminal)
         jobPruner_->scheduleJobPruning(jobLock, pExistingJob);
   }

   // Successfully updated the job.
   return true;
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
