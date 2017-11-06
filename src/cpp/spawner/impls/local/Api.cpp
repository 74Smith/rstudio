/*
 * Api.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#include <atomic>

#include <boost/foreach.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>
#include <core/StringUtils.hpp>

#include <impls/FrameworkCommunicator.hpp>
#include <impls/Job.hpp>

#include "Api.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {
namespace api {

using namespace core;
using namespace plugins;

namespace {

std::atomic<uint64_t> s_responseId(0);

uint64_t nextResponseId()
{
   return s_responseId.fetch_add(1) + 1;
}

} // anyonymous namespace

void getClusterInfo(boost::shared_ptr<ClusterInfoRequest> request)
{
   const boost::shared_ptr<FrameworkCommunicator>& comms = frameworkCommunicator();

   json::Array configParams;
   json::Object param;
   param["name"] = "pamProfile";
   param["valueType"] = "string";
   configParams.push_back(param);

   ClusterInfoResponse response(request->requestId, nextResponseId(), false, core::json::Array(),
                                configParams, core::json::Array());
   comms->sendResponse(response);
}

void submitJob(boost::shared_ptr<SubmitJobRequest> request)
{
   const boost::shared_ptr<FrameworkCommunicator>& comms = frameworkCommunicator();

   uint64_t requestId = request->requestId;
   const json::Object& jobJson = request->job;

   // parse the job
   impls::Job job;
   Error error = Job::fromJson(jobJson, &job);

   if (error)
   {
      std::string errorMessage = "Invalid job object: " + error.getProperty("description");
      comms->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                        ResponseError::InvalidRequest, errorMessage));
      return;
   }

   const std::string& username = request->username;
   if (username.empty())
   {
      comms->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                        ResponseError::InvalidRequest, "Username must not be empty"));
      return;
   }

   std::string pamProfile;
   BOOST_FOREACH(const JobConfig& param, job.config)
   {
      if (param.name == "pamProfile")
      {
         pamProfile = param.value;
         break;
      }
   }

   std::string mountOpts;
   BOOST_FOREACH(const Mount& mount, job.mounts)
   {
      mountOpts += "--mount " + mount.source + ":" + mount.target;
      if (mount.readOnly)
         mountOpts += ":ro ";
   }
   string_utils::trimWhitespace(mountOpts);

   // create an empty launch profile for invoking the sandbox
   // the launch profile is needed to specify the standard input
   // to specify to the sandbox process, but we do not support sending input directly
   r_util::SessionLaunchProfile profile;
   json::Object profileJson = r_util::sessionLaunchProfileToJson(profile);
   std::string stdin = json::write(profileJson);


}

void getJobState(boost::shared_ptr<JobStateRequest> request)
{

}

void getJobStatus(boost::shared_ptr<JobStatusRequest> request)
{

}

void controlJob(boost::shared_ptr<JobControlRequest> request)
{

}

void getJobOutput(boost::shared_ptr<JobOutputRequest> request)
{

}

void getJobResourceUtilization(boost::shared_ptr<JobResourceUtilizationRequest> request)
{

}

} // namespace api
} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio
