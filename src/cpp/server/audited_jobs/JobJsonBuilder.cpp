/*
 * JobJsonBuilder.cpp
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

#include <boost/algorithm/string.hpp>
#include "JobJsonBuilder.hpp"
#include "../job_launcher/Job.hpp"
#include <shared_core/json/Json.hpp>
#include <boost/make_shared.hpp>
#include "AuditedJob.hpp"
#include <core/Log.hpp>

using namespace rstudio::job_launcher::impls;
using namespace rstudio::server::audited_jobs;
using namespace rstudio::core;


namespace rstudio {
namespace server {
namespace audited_jobs {


core::Result<json::Object> jobToJson(JobJsonBuilderInput& jobInput)
{
   json::Object result;

   // Determine the source of the job data
   if (jobInput.maybeJob)
   {
      // Use the Job object as the source
      JobPtr job = jobInput.maybeJob.value();
      result = job->toJson();
   }
   else if (jobInput.maybeAuditedJob)
   {
      AuditedJob auditedJob = jobInput.maybeAuditedJob.value();
      if (auditedJob.launcherData) {
         // Use the launcherData from the AuditedJob as the source
         std::string jobJson = auditedJob.launcherData.value();

         // Parse launcherData from the AuditedJob
         core::Error error = result.parse(jobJson);
         if (error) 
            return Unexpected(error);
      }
      else {
         if (auditedJob.status == AuditedJobStatus::COMPLETED)
         {
            return Unexpected(systemError(boost::system::errc::invalid_argument, "Completed auditedJob does not contain launcherData. This is unexpected.", ERROR_LOCATION));
         }
         else
         {
            return Unexpected(systemError(boost::system::errc::invalid_argument, "Only completed audited jobs can be supplied as the source data for a serialization.", ERROR_LOCATION));
         }
      }
   }
   else
   {
      return Unexpected(systemError(boost::system::errc::invalid_argument, "No job or audited job data available to build JSON", ERROR_LOCATION));
   }

   // Replace the job ID with the audited job ID if auditedJob_ is set
   if (jobInput.maybeAuditedJob)
   {
      AuditedJob auditedJob = jobInput.maybeAuditedJob.value();
      result["id"] = auditedJob.id;
      result["auditing_status"] = statusToString(auditedJob.status);
   }

   // Extract the exe and args from the job
   std::string finalExe;
   std::vector<std::string> finalArgs;
   std::string stdin;

   core::Error error = json::readObject(result, "exe", finalExe);
   if (error)
      return Unexpected(error);

   error = json::readObject(result, "args", finalArgs);
   if (error)
      return Unexpected(systemError(boost::system::errc::invalid_argument, "Failed to read args from job: " + error.asString(), ERROR_LOCATION));
   
   error = json::readObject(result, "stdin", stdin);
   if (error)
      return Unexpected(systemError(boost::system::errc::invalid_argument, "Failed to read args from job: " + error.asString(), ERROR_LOCATION));

   if (boost::algorithm::ends_with(finalExe, "pwb-supervisor"))
   {
      core::json::Value stdInParsed;
      core::Error error = stdInParsed.parse(stdin);
      if (!error)
      {
         core::json::Object launcherConfig = stdInParsed.getObject();

         core::json::Object config;
         std::string parsedExe;
         core::json::Array parsedArgs;

         error = core::json::readObject(launcherConfig, "config", config);
         if (!error)
            error = core::json::readObject(launcherConfig, "executablePath", parsedExe);
         if (!error)
            error = core::json::readObject(config, "args", parsedArgs);

         if (error)
         {
            LOG_ERROR_MESSAGE("Error reading exe and args from job: " + error.asString());
            LOG_ERROR(error);
         }
         else
         {
            finalExe = parsedExe;
            finalArgs.clear();
            for (const core::json::Value& arg : parsedArgs)
            {
               if (arg.isString())
               {
                  finalArgs.push_back(arg.getString());
               }
               else
               {
                  LOG_ERROR_MESSAGE("Error reading args from job: args must be strings");
               }
            }
         }
      }
      else
      {
         LOG_ERROR_MESSAGE("Error parsing stdin JSON: " + error.asString());
         LOG_ERROR(error);
      }
   }

   // Update the result with the final exe and args
   result["exe"] = finalExe;
   result["args"] = json::toJsonArray(finalArgs);
   return result;
}

core::Result<json::Object> jobToJsonResponse(JobJsonBuilderInput& jobInput) {
   json::Object result;
   core::Result<json::Object> jsonResult = jobToJson(jobInput);

   if (!jsonResult) {
      return Unexpected(jsonResult.error());
   }
   
   if (jobInput.maybeAuditedJob) {
      result["audited_job"] = jsonResult.value();
   }
   else {
      result["job"] = jsonResult.value();
   }
   return result;
}

core::Result<json::JsonRpcResponse> jobToJsonRpcResponse(JobJsonBuilderInput& jobInput) {
   json::JsonRpcResponse result;
   core::Result<json::Object> jsonResult = jobToJson(jobInput);

   if (!jsonResult) {
      return Unexpected(jsonResult.error());
   }

   if (jobInput.maybeAuditedJob) {
      result.setField("audited_job", jsonResult.value());
   } else {
      result.setField("job", jsonResult.value());
   }

   result.setResult(true);

   return result;
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
