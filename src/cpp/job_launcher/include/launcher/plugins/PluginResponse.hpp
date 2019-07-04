/*
 * PluginResponse.hpp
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

#ifndef LAUNCHER_PLUGINS_PLUGIN_RESPONSE_HPP
#define LAUNCHER_PLUGINS_PLUGIN_RESPONSE_HPP

#include <vector>

#include <boost/logic/tribool.hpp>

#include <core/Error.hpp>
#include <core/json/RapidJson.hpp>

#include <launcher/plugins/PluginMessage.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

namespace json = core::rapid_json;

// ResponseType enum
// used to deserialize responses into their correct type
struct ResponseType
{
   enum rt
   {
      ErrorResponse = -1,
      Heartbeat = 0,
      BootstrapResponse = 1,
      JobStateResponse = 2,
      JobStatusResponse = 3,
      JobControlResponse = 4,
      JobOutputResponse = 5,
      JobResourceUtilizationResponse = 6,
      JobNetworkResponse = 7,
      ClusterInfoResponse = 8,
      VersionResponse = 9
   };
};

// ResponseError enum
// used to specify error codes in responses
struct ResponseError
{
   enum re
   {
      InvalidResponse = -1,
      UnknownError = 0,
      RequestNotSupported = 1,
      InvalidRequest = 2,
      JobNotFound = 3,
      PluginRestarted = 4,
      Timeout = 5,
      JobNotRunning = 6,
      JobOutputNotFound = 7,
      InvalidJobState = 8,
      JobControlFailure = 9,
      UnsupportedVersion = 10
   };
};

// PluginResponse
// encapsulates a response from a plugin
struct PluginResponse : public PluginMessage
{
public:
   PluginResponse() : requestId(0), responseId(0) {}
   PluginResponse(int messageType, uint64_t requestId = 0, uint64_t responseId = 0);
   PluginResponse(const json::Object& json);

   // helper method to deserialize from json
   // this should be used instead of the individual constructors for each response type
   // because this method can automatically determine the type of the response
   static boost::shared_ptr<PluginResponse> fromJson(const json::Object& json);

   uint64_t requestId;
   uint64_t responseId;
   std::string cluster;
};

// ErrorResponse
// used to indicate when a request has failed
struct ErrorResponse : public PluginResponse
{
   ErrorResponse(uint64_t requestId, uint64_t responseId,
                 int errorCode, const std::string& message);
   ErrorResponse(const json::Object& json);

   virtual int messageType() const { return ResponseType::ErrorResponse; }

   int errorCode;
   std::string errorMessage;
};

typedef boost::function<void(const boost::shared_ptr<ErrorResponse>&)> ErrorResponseHandler;

// HeartbeatResponse
// used to receive heartbeats from a plugin
struct HeartbeatResponse : public PluginResponse
{
   HeartbeatResponse();
   HeartbeatResponse(const json::Object& json);
   int messageType() const { return ResponseType::Heartbeat; }
};

// BootstrapResponse
// used to indicate that the plugin has completed initialization
struct BootstrapResponse : public PluginResponse
{
   BootstrapResponse(uint64_t requestId, uint64_t responseId);
   BootstrapResponse(const json::Object& json);

   virtual int messageType() const { return ResponseType::BootstrapResponse; }
};

// ClusterInfoResponse
// returns detailed cluster information
struct ClusterInfoResponse : public PluginResponse
{
public:
   ClusterInfoResponse(uint64_t requestId, uint64_t responseId, bool supportsContainers,
                       const json::Array& queues, const json::Array& config,
                       const json::Array& resourceLimits,
                       const json::Array& placementConstraints = json::Array());

   ClusterInfoResponse(uint64_t requestId, uint64_t responseId, bool supportsContainers,
                       const json::Array& queues, const json::Array& config,
                       const json::Array& resourceLimits,
                       const json::Array& containerImages,
                       const std::string& defaultImage,
                       bool allowUnknownImages,
                       const json::Array& placementConstraints = json::Array());

   ClusterInfoResponse(const json::Object& json);

   virtual int messageType() const { return ResponseType::ClusterInfoResponse; }
};

typedef boost::function<void(const boost::shared_ptr<ClusterInfoResponse>&)> ClusterInfoResponseHandler;

struct Job
{
   Job(const json::Object& json);

   std::string jobId;
   std::string jobName;
   std::string status;

   bool valid;
};

// JobStateResponse
// returns the current state for the specified job
struct JobStateResponse : public PluginResponse
{
   JobStateResponse(uint64_t requestId, uint64_t responseId, const json::Object& job);
   JobStateResponse(uint64_t requestId, uint64_t responseId, const json::Array& jobs);
   JobStateResponse(const json::Object& json);

   virtual int messageType() const { return ResponseType::JobStateResponse; }

   // vector of jobs to return that satisfy the request
   // this is an array because the request may specify wildcards
   // this does not use the streaming paradigm as this is merely a snapshot-in-time
   // of the current state of the matching jobs
   json::Array jobsJson;
   std::vector<Job> jobs;
};

typedef boost::function<void(const boost::shared_ptr<JobStateResponse>&)> JobStateResponseHandler;

struct StreamSequence
{
   StreamSequence() : requestId(0), seqId(0) {}
   StreamSequence(uint64_t requestId, uint64_t seqId) : requestId(requestId), seqId(seqId) {}

   uint64_t requestId;
   uint64_t seqId;
};

struct MultiStreamResponse : public PluginResponse
{
   MultiStreamResponse(const json::Object& json);
   MultiStreamResponse(int messageType, uint64_t responseId, const std::vector<StreamSequence>& sequences);

   // array of stream sequences this response satisfies
   // this is used to reduce traffic by sending only one update for each
   // "stream" that is listening for the same updates while providing total ordering
   // of the stream for each request
   std::vector<StreamSequence> sequences;
};

// JobStatusResponse
// returns the status for the specified jobs matching the desired criteria
// will return multiple responses until streaming is canceled
struct JobStatusResponse : public MultiStreamResponse
{
   JobStatusResponse(const json::Object& json);
   JobStatusResponse(uint64_t responseId, const std::vector<StreamSequence>& sequences,
                     const json::Object& jobStatusJson);

   virtual int messageType() const { return ResponseType::JobStatusResponse; }

   // represents a small subset of an entire job object
   std::string jobId;
   std::string jobName;
   std::string status;
};

typedef boost::function<void(const boost::shared_ptr<JobStatusResponse>&)> JobStatusResponseHandler;


// JobControlResponse
// returns whether or not a JobControlRequest was successfully delivered to the underlying cluster
// this may not return whether or not the operation completed successfully, as that is usually asynchronous
// if the operation was performed immediately and was successful, operationComplete will be set to true
// if the operation was performed immediately and failed, an ErrorResponse will be returned
// it is recommended to stream updates for the job in question to ensure the actual control
// command completed successfully in the async case
struct JobControlResponse : public PluginResponse
{
   JobControlResponse(const json::Object& json);
   JobControlResponse(uint64_t requestId, uint64_t responseId,
                      const std::string& statusMessage, bool complete);

   virtual int messageType() const { return ResponseType::JobControlResponse; }

   std::string statusMessage;
   bool operationComplete;
};

typedef boost::function<void(const boost::shared_ptr<JobControlResponse>&)> JobControlResponseHandler;


// JobOutputResponse
// returns the next chunk of output from the job specified in the request
// will return multiple responses until streaming is canceled
struct JobOutputResponse : public PluginResponse
{
   JobOutputResponse(const json::Object& json);
   JobOutputResponse(uint64_t requestId, uint64_t responseId, const json::Object& output, bool complete);

   virtual int messageType() const { return ResponseType::JobOutputResponse; }

   // stream sequence id for ensuring proper ordering
   // this should ALWAYS start at 1
   int seqId;

   std::string output;
   std::string outputType;
   bool complete;
};

typedef boost::function<void(const boost::shared_ptr<JobOutputResponse>&)>
   JobOutputResponseHandler;

// JobResourceUtilizationResponse
// returns the latest snapshot of a job's resource utilization
// will return multiple responses until streaming is canceled
struct JobResourceUtilizationResponse : public MultiStreamResponse
{
   JobResourceUtilizationResponse(const json::Object& json);
   JobResourceUtilizationResponse(uint64_t responseId, bool complete,
                                  const std::vector<StreamSequence>& sequences,
                                  const json::Object& json);

   virtual int messageType() const { return ResponseType::JobResourceUtilizationResponse; }

   bool complete;
};

typedef boost::function<void(const boost::shared_ptr<JobResourceUtilizationResponse>&)>
        JobResourceUtilizationResponseHandler;

// JobNetworkResponse
// returns the network information of the host running a job
struct JobNetworkResponse : public PluginResponse
{
   JobNetworkResponse(const json::Object& json);
   JobNetworkResponse(uint64_t requestId, uint64_t responseId,
                      const std::string& host, const std::vector<std::string>& ipAddrs);

   virtual int messageType() const { return ResponseType::JobNetworkResponse; }

   std::string host;
   std::vector<std::string> ipAddresses;
};

typedef boost::function<void(const boost::shared_ptr<JobNetworkResponse>&)>
        JobNetworkResponseHandler;

// Version Response
// returns the plugin api version that the plugin is using. If the major versions match, the plugin is comaptible
// with the launcher.
struct VersionResponse : public PluginResponse
{
   VersionResponse(const json::Object& json);
   VersionResponse(uint64_t requestId, uint64_t responseId, int major, int minor, int hotfix);

   virtual int messageType() const { return ResponseType::VersionResponse; }

   int majorVersion;
   int minorVersion;
   int hotfix;
};

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_PLUGINS_PLUGIN_RESPONSE_HPP

