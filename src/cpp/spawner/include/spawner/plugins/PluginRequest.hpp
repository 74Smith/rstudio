/*
 * PluginRequest.hpp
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

#ifndef SPAWNER_PLUGINS_PLUGIN_REQUEST_HPP
#define SPAWNER_PLUGINS_PLUGIN_REQUEST_HPP

#include <core/Error.hpp>
#include <core/json/Json.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

// RequestType enum
// used to inform the plugin of the request type
enum class RequestType
{
   Heartbeat = 0,
   ClusterInfoRequest = 1,
   JobStateRequest = 2,
   JobStatusRequest = 3,
   JobControlRequest = 4,
   JobOutputRequest = 5,
   JobResourceUtilizationRequest = 6
};

// JobOperation enum
// used to specify an action to perform on a job to control its state
enum class JobOperation
{
   Suspend = 0,
   Resume = 1,
   Kill = 2
};

// PluginRequest
// encapsulates a request to a plugin
class PluginRequest
{
public:
   // writes the request to JSON
   std::string toJson()
   {
      std::stringstream stream;
      core::json::write(data_, stream);
      return stream.str();
   }

protected:
   PluginRequest(RequestType type, uint64_t requestId, const std::string& username) :
      type_(type), requestId_(requestId), username_(username) {}

   RequestType type_;
   uint64_t requestId_;
   std::string username_;

   // json object that stores the request data
   core::json::Object data_;
};

// HeartbeatRequest
// used to send heartbeats to a plugin
class HeartbeatRequest : public PluginRequest
{
public:
   HeartbeatRequest() :
      PluginRequest(RequestType::Heartbeat, 0, "") {}
};

// ClusterInfoRequest
// used to get detailed cluster information
class ClusterInfoRequest : public PluginRequest
{
public:
   ClusterInfoRequest(uint64_t requestId, const std::string& username) :
      PluginRequest(RequestType::ClusterInfoRequest, requestId, username) {}
};

class JobStateRequest : public PluginRequest
{
public:
   JobStateRequest(uint64_t requestId, const std::string& username, const std::string& jobId) :
      PluginRequest(RequestType::JobStateRequest, requestId, username),
      jobId_(jobId) {}

private:
   // job to get state for (only one per request)
   std::string jobId_;
};

// JobStatusRequest
// used to get the status updates for a job or multiple jobs at once
class JobStatusRequest : public PluginRequest
{
public:
   JobStatusRequest(uint64_t requestId, const std::string& username, const std::string& jobId) :
      PluginRequest(RequestType::JobStatusRequest, requestId, username),
      jobId_(jobId) {}

private:
   // optional date range filtering
   std::string startTime_;
   std::string endTime_;

   // optional specific job to get status for
   // a * represents all jobs for the particular user
   std::string jobId_;

   // flag used to indicate whether or not to cancel the outstanding operation
   // this can be used to stop streaming updates when they are no longer needed
   // when canceling a stream, you must specify the original request ID used to make the request
   bool cancel_;
};

// JobControlRequest
// used to request a job be controlled in some way, such as to suspend/stop/resume it
class JobControlRequest : public PluginRequest
{
public:
   JobControlRequest(uint64_t requestId, const std::string& username,
                     const std::string& jobId, JobOperation operation) :
      PluginRequest(RequestType::JobControlRequest, requestId, username),
      jobId_(jobId), operation_(operation) {}

private:
   std::string jobId_;
   JobOperation operation_;
};


// JobOutputRequest
// used to get output (stdout/stderr) of the job
class JobOutputRequest : public PluginRequest
{
public:
   JobOutputRequest(uint64_t requestId, const std::string& username, const std::string& jobId) :
      PluginRequest(RequestType::JobOutputRequest, requestId, username),
      jobId_(jobId), cancel_(false) {}

   JobOutputRequest(uint64_t requestId, const std::string& username, const std::string& jobId, bool cancel) :
      JobOutputRequest(requestId, username, jobId), cancel_(cancel) {}

private:
   std::string jobId_;

   // flag used to indicate whether or not to cancel the outstanding operation
   // this can be used to stop streaming updates when they are no longer needed
   // when canceling a stream, you must specify the original request ID used to make the request
   bool cancel_;
};

// JobResourceUtilizationRequest
// used to get continuous updates about a job's resource utilization
class JobResourceUtilizationRequest : public PluginRequest
{
public:
   JobResourceUtilizationRequest(uint64_t requestId, const std::string& username, const std::string& jobId) :
      PluginRequest(RequestType::JobOutputRequest, requestId, username),
      jobId_(jobId), cancel_(false) {}

   JobResourceUtilizationRequest(uint64_t requestId, const std::string& username,
                                 const std::string& jobId, bool cancel) :
      JobResourceUtilizationRequest(requestId, username, jobId), cancel_(cancel) {}

private:
   std::string jobId_;

   // flag used to indicate whether or not to cancel the outstanding operation
   // this can be used to stop streaming updates when they are no longer needed
   // when canceling a stream, you must specify the original request ID used to make the request
   bool cancel_;
};

} // namespace plugins
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_PLUGINS_PLUGIN_REQUEST_HPP

