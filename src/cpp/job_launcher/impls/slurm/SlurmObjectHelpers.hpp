/*
* SlurmObjectHelpers.hpp
*
* Copyright (C) 2020 by RStudio, PBC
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

#include <shared_core/Error.hpp>

#include <impls/Job.hpp>

#include "SlurmApi.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

struct SlurmCommand;

core::Error formatUserStoragePath(
   const std::string& user,
   const std::string& userStoragePath,
   std::string* pFormattedPath);

bool isDefaultSlurmOutputFile(const JobPtr& pJob, const std::string& filePath);
void parseExitCode(const std::string& exitCode,
                   boost::optional<int>* pExitCode,
                   boost::optional<int>* pSignal);

core::Error parseSlurmNodes(const std::string& nodesStr, NodeList* pNodeList);

core::Error parseSlurmMetrics(const std::string& metricsStr, SlurmMetric* pSlurmMetric);

core::Error parseSlurmJob(const std::string& jobStr, std::set<std::string>* pJobsToSkip, JobDesc* pJobDesc);
core::Error parseSlurmJobSummary(const std::string& summaryStr, bool shortFormat, std::set<std::string>* pJobsToSkip, JobDesc* pSummary);
core::Error parseSlurmJobSummary(const std::string& summaryStr, std::set<std::string>* pJobsToSkip, JobDesc* pSummary);
core::Error parseSlurmJobs(const std::string& jobsStr, std::set<std::string>* pJobsToSkip, JobList* pJobList);
core::Error parseSlurmJobSummaries(const std::string& summariesStr,
                                   bool shortFormat,
                                   std::set<std::string>* pJobsToSkip,
                                   JobList* pSummaries);
core::Error parseSlurmJobSummaries(const std::string& summariesStr,std::set<std::string>* pJobsToSkip, JobList* pSummaries);

core::Error getLastUpdateTime(const JobDesc& slurmJob,
                              const std::string& jobStatus,
                              SlurmTimeZonePtr slurmTz,
                              boost::posix_time::ptime* pLastUpdateTime);
core::Error updateJobInfo(const JobDesc& slurmJob, SlurmTimeZonePtr slurmTz, JobPtr pJob);
core::Error slurmJobToJob(const JobDesc& slurmJob, SlurmTimeZonePtr slurmTz, JobPtr* ppJob);

core::Error jobToSlurmCommand(JobPtr pJob, bool setUser, const std::string& defaultOutputDir,
                              std::string* pFullName, SlurmCommand* pSlurmJob);

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
