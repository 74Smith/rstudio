/*
 * PluginRequest.hpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#ifndef LAUNCHER_PLUGINS_PLUGIN_REQUEST_HPP
#define LAUNCHER_PLUGINS_PLUGIN_REQUEST_HPP

#include <set>
#include <sstream>

#include <boost/function.hpp>
#include <boost/optional.hpp>

#include <core/Error.hpp>
#include <core/json/Json.hpp>

#include <launcher/plugins/PluginMessage.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

// RequestType enum
// used to inform the plugin of the request type
struct RequestType
{
   enum rt
   {
      Heartbeat = 0,
      BootstrapRequest = 1,
      SubmitJobRequest = 2,
      JobStateRequest = 3,
      JobStatusRequest = 4,
      JobControlRequest = 5,
      JobOutputRequest = 6,
      JobResourceUtilizationRequest = 7,
      JobNetworkRequest = 8,
      ClusterInfoRequest = 9
   };
};

typedef std::map<std::string, int> NameToValueMap;
static bool enumStringToValue(const NameToValueMap& map, const std::string& operation, int* pOut)
{
   NameToValueMap::const_iterator iter = map.find(operation);
   if (iter == map.end())
      return false;

   *pOut = iter->second;
   return true;
}

typedef std::map<int, std::string> ValueToNameMap;
static bool enumValueToString(const ValueToNameMap& map, int operation, std::string* pOut)
{
   ValueToNameMap::const_iterator iter = map.find(operation);
   if (iter == map.end())
      return false;

   *pOut = iter->second;
   return true;
}

// JobOperation enum
// used to specify an action to perform on a job to control its state
struct JobOperation
{
   enum operations
   {
      Suspend = 0,
      Resume = 1,
      Stop = 2,
      Kill = 3,
      Cancel = 4
   };

   static const NameToValueMap nameToValue;
   static const ValueToNameMap valueToName;

   static bool fromString(const std::string& operation, int* pOut)
   {
      return enumStringToValue(nameToValue, operation, pOut);
   }

   static bool toString(int operation, std::string* pOut)
   {
      return enumValueToString(valueToName, operation, pOut);
   }
};

// JobOutputType enum
// used to specify filter type when getting job output
struct JobOutputType
{
   enum outputTypes
   {
      Stdout = 0,
      Stderr = 1,
      Both = 2
   };

   static const NameToValueMap nameToValue;
   static const ValueToNameMap valueToName;

   static bool fromString(const std::string& operation, int* pOut)
   {
      return enumStringToValue(nameToValue, operation, pOut);
   }

   static bool toString(int operation, std::string* pOut)
   {
      return enumValueToString(valueToName, operation, pOut);
   }
};

// PluginRequest
// encapsulates a request to a plugin
struct PluginRequest : public PluginMessage
{
   PluginRequest(int messageType,
                 uint64_t requestId,
                 const std::string& requestUsername,
                 const std::string& username);
   PluginRequest(const core::json::Object& object);

   // writes the request to JSON
   std::string toJson() const
   {
      std::stringstream stream;
      core::json::write(data, stream);
      return stream.str();
   }

   // helper method to deserialize from json
   static boost::shared_ptr<PluginRequest> fromJson(const core::json::Object& json);

   uint64_t requestId;

   // the unadulterated username that came in with the request
   std::string requestUsername;

   // the transformed username
   std::string username;
};

// HeartbeatRequest
// used to send heartbeats to a plugin
struct HeartbeatRequest : public PluginRequest
{
   HeartbeatRequest();
   HeartbeatRequest(const core::json::Object& json);

   virtual int messageType() const { return RequestType::Heartbeat; }
};

// BootstrapRequest
// used to ensure that the plugin has finished bootstrapping
// and is available to receive requests
struct BootstrapRequest : public PluginRequest
{
   BootstrapRequest();
   BootstrapRequest(const core::json::Object& json);

   virtual int messageType() const { return RequestType::BootstrapRequest; }

   int majorVersion;
   int minorVersion;
   int patch;
};

typedef boost::function<void(boost::shared_ptr<BootstrapRequest>)> BootstrapRequestHandler;

// ClusterInfoRequest
// used to get detailed cluster information
struct ClusterInfoRequest : public PluginRequest
{
   ClusterInfoRequest(uint64_t requestId,
                      const std::string& requestUsername,
                      const std::string& username);
   ClusterInfoRequest(const core::json::Object& json);

   virtual int messageType() const { return RequestType::ClusterInfoRequest; }
};

typedef boost::function<void(boost::shared_ptr<ClusterInfoRequest>)> ClusterInfoRequestHandler;

// SubmitJobRequest
// used to submit a new job to the cluster
struct SubmitJobRequest : public PluginRequest
{
   SubmitJobRequest(uint64_t requestId,
                    const std::string& requestUsername,
                    const std::string& username,
                    const core::json::Object& job);
   SubmitJobRequest(const core::json::Object& json);

   virtual int messageType() const { return RequestType::SubmitJobRequest; }

   // json object which represents the job
   core::json::Object job;
};

typedef boost::function<void(boost::shared_ptr<SubmitJobRequest>)> SubmitJobRequestHandler;

// SubmitStateRequest
// used to get current state of a job
struct JobStateRequest : public PluginRequest
{
   JobStateRequest(uint64_t requestId,
                   const std::string& requestUsername,
                   const std::string& username,
                   const std::string& encodedJobId,
                   const std::string& jobId,
                   const boost::optional<std::set<std::string> >& fields = boost::none,
                   const boost::optional<std::vector<std::string> >& tags = boost::none,
                   const boost::optional<std::string>& startTime = boost::none,
                   const boost::optional<std::string>& endTime = boost::none,
                   const boost::optional<std::vector<std::string> >& statuses = boost::none);
   JobStateRequest(const core::json::Object& json);

   virtual int messageType() const { return RequestType::JobStateRequest; }

   // job to get state for
   // a * represents all jobs for the particular user
   std::string encodedJobId;
   std::string jobId;

   // field filtering - only these fields (and jobId) should be returned
   // jobID MUST be returned under all circumstances!
   boost::optional<std::set<std::string> > fields;

   // tag filtering
   // only applicable when jobId is * (all jobs)
   boost::optional<std::vector<std::string> > tags;

   // optional date range filtering
   // only applicable when jobId is * (all jobs)
   boost::optional<std::string> startTime;
   boost::optional<std::string> endTime;

   // optional status filtering
   boost::optional<std::vector<std::string> > statuses;
};

typedef boost::function<void(boost::shared_ptr<JobStateRequest>)> JobStateRequestHandler;

// JobStatusRequest
// used to get the status updates for a job or multiple jobs at once
struct JobStatusRequest : public PluginRequest
{
   JobStatusRequest(uint64_t requestId,
                    const std::string& requestUsername,
                    const std::string& username,
                    const std::string& encodedJobId,
                    const std::string& jobId,
                    bool cancel = false);
   JobStatusRequest(const core::json::Object& json);

   virtual int messageType() const { return RequestType::JobStatusRequest; }

   // specific job to get status for
   // a * represents all jobs for the particular user
   std::string encodedJobId;
   std::string jobId;

   // flag used to indicate whether or not to cancel the outstanding operation
   // this can be used to stop streaming updates when they are no longer needed
   // when canceling a stream, you must specify the original request ID used to make the request
   bool cancel;
};

typedef boost::function<void(boost::shared_ptr<JobStatusRequest>)> JobStatusRequestHandler;

// JobControlRequest
// used to request a job be controlled in some way, such as to suspend/stop/resume it
struct JobControlRequest : public PluginRequest
{
   JobControlRequest(uint64_t requestId,
                     const std::string& requestUsername,
                     const std::string& username,
                     const std::string& encodedJobId,
                     const std::string& jobId,
                     int operation);
   JobControlRequest(const core::json::Object& json);

   virtual int messageType() const { return RequestType::JobControlRequest; }

   std::string encodedJobId;
   std::string jobId;
   int operation;
};

typedef boost::function<void(boost::shared_ptr<JobControlRequest>)> JobControlRequestHandler;

// JobOutputRequest
// used to get output (stdout/stderr) of the job
struct JobOutputRequest : public PluginRequest
{
   explicit JobOutputRequest(uint64_t requestId,
                             const std::string& requestUsername,
                             const std::string& username,
                             const std::string& encodedJobId,
                             const std::string& jobId,
                             bool cancel = false);
   explicit JobOutputRequest(uint64_t requestId,
                             const std::string& requestUsername,
                             const std::string& username,
                             const std::string& encodedJobId,
                             const std::string& jobId,
                             int outputType);
   explicit JobOutputRequest(const core::json::Object& json);

   virtual int messageType() const { return RequestType::JobOutputRequest; }

   std::string encodedJobId;
   std::string jobId;
   int outputType;

   // flag used to indicate whether or not to cancel the outstanding operation
   // this can be used to stop streaming updates when they are no longer needed
   // when canceling a stream, you must specify the original request ID used to make the request
   bool cancel;
};

typedef boost::function<void(boost::shared_ptr<JobOutputRequest>)> JobOutputRequestHandler;

// JobResourceUtilizationRequest
// used to get continuous updates about a job's resource utilization
struct JobResourceUtilizationRequest : public PluginRequest
{
   JobResourceUtilizationRequest(uint64_t requestId,
                                 const std::string& requestUsername,
                                 const std::string& username,
                                 const std::string& encodedJobId,
                                 const std::string& jobId,
                                 bool cancel = false);
   JobResourceUtilizationRequest(const core::json::Object& json);

   virtual int messageType() const { return RequestType::JobResourceUtilizationRequest; }

   std::string encodedJobId;
   std::string jobId;

   // flag used to indicate whether or not to cancel the outstanding operation
   // this can be used to stop streaming updates when they are no longer needed
   // when canceling a stream, you must specify the original request ID used to make the request
   bool cancel;
};

typedef boost::function<void(boost::shared_ptr<JobResourceUtilizationRequest>)>
JobResourceUtilizationRequestHandler;

// JobNetworkRequest
// used to get network information for the host running a job
struct JobNetworkRequest : public PluginRequest
{
   JobNetworkRequest(uint64_t requestId,
                     const std::string& requestUsername,
                     const std::string& username,
                     const std::string& encodedJobId,
                     const std::string& jobId);
   JobNetworkRequest(const core::json::Object& json);

   virtual int messageType() const { return RequestType::JobNetworkRequest; }

   std::string encodedJobId;
   std::string jobId;
};

typedef boost::function<void(boost::shared_ptr<JobNetworkRequest>)>
JobNetworkRequestHandler;

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_PLUGINS_PLUGIN_REQUEST_HPP

