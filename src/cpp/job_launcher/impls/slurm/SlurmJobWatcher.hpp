/*
* SlurmJobWatcher.hpp
*
* Copyright (C) 2019 by RStudio, Inc.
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

#ifndef LAUNCHER_IMPLS_SLURM_JOB_WATCHER_HPP
#define LAUNCHER_IMPLS_SLURM_JOB_WATCHER_HPP

#include <boost/enable_shared_from_this.hpp>

#include <shared_core/Error.hpp>

#include <impls/JobPruner.hpp>
#include <impls/JobRepository.hpp>
#include <impls/JobStatusNotifier.hpp>

#include "SlurmApi.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

// Watches for new RStudio slurm jobs and job status changes.
class SlurmJobWatcher : public boost::enable_shared_from_this<SlurmJobWatcher>
{
public:
   SlurmJobWatcher(const SlurmTimeZonePtr& slurmTz,
                   const SlurmApiPtr& slurmApi,
                   const JobRepositoryPtr& jobRepository,
                   const JobStatusNotifierPtr& notifier,
                   const JobPrunerPtr& jobPruner);

   ~SlurmJobWatcher();

   core::Error initialize();

private:
   typedef boost::shared_ptr<SlurmJobWatcher> SharedThis;

   SlurmTimeZonePtr slurmTz_;
   SlurmApiPtr slurmApi_;
   JobRepositoryPtr jobRepository_;
   JobStatusNotifierPtr notifier_;
   JobPrunerPtr jobPruner_;

   boost::shared_ptr<bool> cancelStreamFlag_;
   boost::shared_ptr<boost::mutex> mutex_;

   bool updateJob(const JobDesc& jobDesc, JobPtr pExistingJob);
};

typedef boost::shared_ptr<SlurmJobWatcher> SlurmJobWatcherPtr;

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
