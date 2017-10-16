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

#include <boost/optional.hpp>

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
   SubmitJobRequest = 2,
   JobStateRequest = 3,
   JobStatusRequest = 4,
   JobControlRequest = 5,
   JobOutputRequest = 6,
   JobResourceUtilizationRequest = 7
};

// JobOperation enum
// used to specify an action to perform on a job to control its state
struct JobOperation
{
   enum operations
   {
      Suspend = 0,
      Resume = 1,
      Kill = 2
   };

   typedef std::map<std::string, int> NameToValueMap;
   static const NameToValueMap nameToValue;

   static bool fromString(const std::string& operation, int* pOut)
   {
      NameToValueMap::const_iterator iter = nameToValue.find(operation);
      if (iter == nameToValue.end())
         return false;

      *pOut = iter->second;
      return true;
   }
};

// PluginRequest
// encapsulates a request to a plugin
struct PluginRequest
{
   PluginRequest(RequestType type, uint64_t requestId, const std::string& username);

   // writes the request to JSON
   std::string toJson() const
   {
      std::stringstream stream;
      core::json::write(data, stream);
      return stream.str();
   }

   RequestType type;
   uint64_t requestId;
   std::string username;

   // json object that stores the request data
   core::json::Object data;
};

// HeartbeatRequest
// used to send heartbeats to a plugin
struct HeartbeatRequest : public PluginRequest
{
   HeartbeatRequest();
};

// ClusterInfoRequest
// used to get detailed cluster information
struct ClusterInfoRequest : public PluginRequest
{
   ClusterInfoRequest();
};

// SubmitJobRequest
// used to submit a new job to the cluster
struct SubmitJobRequest : public PluginRequest
{
   SubmitJobRequest(uint64_t requestId, const std::string& username, const core::json::Object& job);

   // json object which represents the job
   core::json::Object job;
};

// SubmitStateRequest
// used to get current state of a job
struct JobStateRequest : public PluginRequest
{
   JobStateRequest(uint64_t requestId, const std::string& username,
                   const std::string& jobId,
                   const boost::optional<std::string>& startTime = boost::none,
                   const boost::optional<std::string>& endTime = boost::none);

   // job to get state for
   // a * represents all jobs for the particular user
   std::string jobId;

   // optional date range filtering
   // only applicable when jobId is * (all jobs)
   boost::optional<std::string> startTime;
   boost::optional<std::string> endTime;
};

// JobStatusRequest
// used to get the status updates for a job or multiple jobs at once
struct JobStatusRequest : public PluginRequest
{
   JobStatusRequest(uint64_t requestId, const std::string& username,
                    const std::string& jobId, bool cancel = false);

   // specific job to get status for
   // a * represents all jobs for the particular user
   std::string jobId;

   // flag used to indicate whether or not to cancel the outstanding operation
   // this can be used to stop streaming updates when they are no longer needed
   // when canceling a stream, you must specify the original request ID used to make the request
   bool cancel;
};

// JobControlRequest
// used to request a job be controlled in some way, such as to suspend/stop/resume it
struct JobControlRequest : public PluginRequest
{
   JobControlRequest(uint64_t requestId, const std::string& username,
                     const std::string& jobId, int operation);

   std::string jobId;
   int operation;
};


// JobOutputRequest
// used to get output (stdout/stderr) of the job
struct JobOutputRequest : public PluginRequest
{
   JobOutputRequest(uint64_t requestId, const std::string& username, const std::string& jobId,
                    bool cancel = false);

   std::string jobId;

   // flag used to indicate whether or not to cancel the outstanding operation
   // this can be used to stop streaming updates when they are no longer needed
   // when canceling a stream, you must specify the original request ID used to make the request
   bool cancel;
};

// JobResourceUtilizationRequest
// used to get continuous updates about a job's resource utilization
struct JobResourceUtilizationRequest : public PluginRequest
{
   JobResourceUtilizationRequest(uint64_t requestId, const std::string& username, const std::string& jobId,
                                 bool cancel = false);

   std::string jobId;

   // flag used to indicate whether or not to cancel the outstanding operation
   // this can be used to stop streaming updates when they are no longer needed
   // when canceling a stream, you must specify the original request ID used to make the request
   bool cancel;
};

} // namespace plugins
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_PLUGINS_PLUGIN_REQUEST_HPP

