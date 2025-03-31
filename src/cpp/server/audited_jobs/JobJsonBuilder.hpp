/*
 * JobJsonBuilder.hpp
 *
 * Copyright (C) 2025 by RStudio, PBC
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
#ifndef JOB_JSON_BUILDER_HPP
#define JOB_JSON_BUILDER_HPP

#include "../job_launcher/Job.hpp"
#include <boost/optional.hpp>
#include "../audited_jobs/AuditedJob.hpp"

using namespace rstudio::job_launcher::impls;

namespace rstudio {
namespace server {
namespace audited_jobs {

/**
 * These helper methods are used to build a JSON representation of a Job or Audited Job object. 
 * This also adjust the exe + args of the json representation to return it to the values that the 
 * user supplied rather then the values that were adjusted to run PWB supervisor. This should be used 
 * when displaying a job to the end user.
*/

struct JobJsonBuilderInput {
   boost::optional<JobPtr> maybeJob;
   boost::optional<AuditedJob> maybeAuditedJob;
   /**
    * The json serialization will be based on the jobs json serialization. This is output as a job.
    */
   JobJsonBuilderInput(const JobPtr& job)  {
      maybeJob.emplace(job);
      maybeAuditedJob = boost::none;
   }
   /**
    * The json serialization will be based on the audited jobs launcherData. This is output as an audited job.
    */
   JobJsonBuilderInput(const AuditedJob& auditedJob) {
      maybeJob = boost::none;
      maybeAuditedJob.emplace(auditedJob);
   }
   /**
    * The json serialization will be based on the jobs json serialization but include some elements from the audited job.  
    * This is output as an audited job.
    */
   JobJsonBuilderInput(const JobPtr& job, const AuditedJob& auditedJob) {
      maybeJob.emplace(job);
      maybeAuditedJob.emplace(auditedJob);
   }
   /**
    * The json serialization will be based on the jobs json serialization but include some elements from the audited job if present.
    * This is output as an audited job or a job.
    */
   JobJsonBuilderInput(const JobPtr& job, const boost::optional<AuditedJob>& auditedJob) {
      maybeJob.emplace(job);
      maybeAuditedJob = auditedJob;
   }
};

core::Result<json::Object> jobToJson(JobJsonBuilderInput& jobInput);
core::Result<json::Object> jobToJsonResponse(JobJsonBuilderInput& jobInput);
core::Result<json::JsonRpcResponse> jobToJsonRpcResponse(JobJsonBuilderInput& job);

} // namespace audited_jobs
} // namespace server
} // namespace rstudio

#endif
