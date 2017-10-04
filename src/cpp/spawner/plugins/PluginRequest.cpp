/*
 * PluginRequest.cpp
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

#include <spawner/plugins/PluginRequest.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

PluginRequest::PluginRequest(RequestType type, uint64_t requestId, const std::string& username) :
   type(type), requestId(requestId), username(username)
{
   data["type"] = static_cast<int>(type);
   data["requestId"] = requestId;
   if (!username.empty())
      data["username"] = username;
}

HeartbeatRequest::HeartbeatRequest() :
   PluginRequest(RequestType::Heartbeat, 0, "")
{
}

ClusterInfoRequest::ClusterInfoRequest():
   PluginRequest(RequestType::ClusterInfoRequest, 0, "")
{
}

SubmitJobRequest::SubmitJobRequest(uint64_t requestId, const std::string& username,
                                   const std::string& clusterName, const core::json::Object& job) :
   PluginRequest(RequestType::SubmitJobRequest, requestId, username), cluster(clusterName)
{
   data = job;
}

JobStateRequest::JobStateRequest(uint64_t requestId, const std::string& username, const std::string& jobId) :
   PluginRequest(RequestType::JobStateRequest, requestId, username)
{
   data["jobId"] = jobId;
}

JobStatusRequest::JobStatusRequest(uint64_t requestId, const std::string& username,
                                   const std::string& jobId,
                                   const boost::optional<std::string>& startTime,
                                   const boost::optional<std::string>& endTime,
                                   bool cancel) :
   PluginRequest(RequestType::JobStatusRequest, requestId, username),
   jobId(jobId), startTime(startTime), endTime(endTime), cancel(cancel)
{
   data["jobId"] = jobId;
   data["cancel"] = cancel;

   if (startTime)
      data["startTime"] = startTime.get();
   if (endTime)
      data["endTime"] = endTime.get();
}

JobControlRequest::JobControlRequest(uint64_t requestId, const std::string& username,
                                     const std::string& jobId, JobOperation operation) :
   PluginRequest(RequestType::JobControlRequest, requestId, username),
   jobId(jobId), operation(operation)
{
   data["jobId"] = jobId;
   data["operation"] = static_cast<int>(operation);
}

JobOutputRequest::JobOutputRequest(uint64_t requestId, const std::string& username,
                                   const std::string& jobId, bool cancel) :
   PluginRequest(RequestType::JobOutputRequest, requestId, username),
   jobId(jobId), cancel(cancel)
{
   data["jobId"] = jobId;
   data["cancel"] = cancel;
}

JobResourceUtilizationRequest::JobResourceUtilizationRequest(uint64_t requestId, const std::string& username,
                                                             const std::string& jobId, bool cancel) :
   PluginRequest(RequestType::JobOutputRequest, requestId, username),
   jobId(jobId), cancel(cancel)
{
   data["jobId"] = jobId;
   data["cancel"] = cancel;
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio

