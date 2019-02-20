/*
* SlurmObjectHelpers.hpp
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

#ifndef LAUNCHER_IMPLS_SLURM_SLURM_OBJECT_HELPERS_HPP
#define LAUNCHER_IMPLS_SLURM_SLURM_OBJECT_HELPERS_HPP

#include <core/Error.hpp>

#include <impls/Job.hpp>

#include "SlurmApi.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

struct SlurmCommand;

bool isDefaultSlurmOutputFile(const JobPtr& pJob, const std::string& filePath);

core::Error parseSlurmJob(const std::string& jobStr, JobDesc* job);
core::Error parseSlurmJobSummary(const std::string& summaryStr, JobDesc* summary);
core::Error parseSlurmJobs(const std::string& jobsStr, JobList* jobs);
core::Error parseSlurmJobSummaries(const std::string& summariesStr, JobList* summaries);

core::Error updateJobInfo(const JobDesc& slurmJob, JobPtr pJob);
core::Error slurmJobToJob(const JobDesc& slurmJob, JobPtr* ppJob);

core::Error jobToSlurmCommand(JobPtr pJob, bool setUser, std::string* fullName, SlurmCommand* slurmJob);

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
