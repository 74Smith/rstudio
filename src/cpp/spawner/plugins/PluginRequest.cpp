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
   type_(type), requestId_(requestId), username_(username)
{
   data_["type"] = static_cast<int>(type);

   if (requestId > 0)
      data_["requestId"] = requestId;
   if (!username.empty())
      data_["username"] = username;
}

HeartbeatRequest::HeartbeatRequest() :
   PluginRequest(RequestType::Heartbeat, 0, "")
{
}

ClusterInfoRequest::ClusterInfoRequest():
   PluginRequest(RequestType::ClusterInfoRequest, 0, "")
{
}

JobStateRequest::JobStateRequest(uint64_t requestId, const std::string& username, const std::string& jobId) :
   PluginRequest(RequestType::JobStateRequest, requestId, username)
{
   data_["jobId"] = jobId;
}

JobStatusRequest::JobStatusRequest(uint64_t requestId, const std::string& username,
                                   const std::string& jobId,
                                   const boost::optional<std::string>& startTime,
                                   const boost::optional<std::string>& endTime,
                                   bool cancel) :
   PluginRequest(RequestType::JobStatusRequest, requestId, username),
   jobId_(jobId), startTime_(startTime), endTime_(endTime), cancel_(cancel)
{
   data_["jobId"] = jobId;
   data_["cancel"] = cancel;

   if (startTime)
      data_["startTime"] = startTime.get();
   if (endTime)
      data_["endTime"] = endTime.get();
}

JobControlRequest::JobControlRequest(uint64_t requestId, const std::string& username,
                                     const std::string& jobId, JobOperation operation) :
   PluginRequest(RequestType::JobControlRequest, requestId, username),
   jobId_(jobId), operation_(operation)
{
   data_["jobId"] = jobId;
   data_["operation"] = static_cast<int>(operation);
}

JobOutputRequest::JobOutputRequest(uint64_t requestId, const std::string& username,
                                   const std::string& jobId, bool cancel) :
   PluginRequest(RequestType::JobOutputRequest, requestId, username),
   jobId_(jobId), cancel_(cancel)
{
   data_["jobId"] = jobId;
   data_["cancel"] = cancel;
}

JobResourceUtilizationRequest::JobResourceUtilizationRequest(uint64_t requestId, const std::string& username,
                                                             const std::string& jobId, bool cancel) :
   PluginRequest(RequestType::JobOutputRequest, requestId, username),
   jobId_(jobId), cancel_(cancel)
{
   data_["jobId"] = jobId;
   data_["cancel"] = cancel;
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio

