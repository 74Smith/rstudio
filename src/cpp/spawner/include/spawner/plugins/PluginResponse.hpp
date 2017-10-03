/*
 * PluginResponse.hpp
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

#ifndef SPAWNER_PLUGINS_PLUGIN_RESPONSE_HPP
#define SPAWNER_PLUGINS_PLUGIN_RESPONSE_HPP

#include <vector>

#include <boost/logic/tribool.hpp>

#include <core/Error.hpp>
#include <core/json/Json.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

// ResponseType enum
// used to deserialize responses into their correct type
enum class ResponseType : int
{
   Heartbeat = 0,
   ClusterInfoResponse = 1,
   JobStateResponse = 2,
   JobStatusResponse = 3,
   JobControlResponse = 4,
   JobOutputResponse = 5,
   JobResourceUtilizationResponse = 6
};

// PluginResponse
// encapsulates a response from a plugin
class PluginResponse
{
public:
   // helper method to deserialize from json
   // this should be used instead of the invidiual constructors for each response type
   // because this method can automatically determine the type of the response
   static boost::shared_ptr<PluginResponse> fromJson(const core::json::Object& json);

   // used to get the underlying response type of the instance
   virtual ResponseType responseType() const = 0;

   // determines whether or not the response is valid
   // children should only overwrite isValid_ if they are not valid
   // otherwise if they are, leave the field alone to use the base's value
   bool isValid();

protected:
   PluginResponse() : type_(0), requestId_(0), responseId_(0), isValid_(true) {}
   PluginResponse(const core::json::Object& json);

   // note we use the underlying integral type instead of the enum
   // this is so the JSON parser can properly deserialize for us
   int type_;
   boost::tribool isCorrectType_;

   uint64_t requestId_;
   uint64_t responseId_;
   core::json::Object data_;
   bool isValid_;

private:
   bool isCorrectType() const;
};

// HeartbeatResponse
// used to receive heartbeats from a plugin
class HeartbeatResponse : public PluginResponse
{
public:
   HeartbeatResponse(const core::json::Object& json);
   ResponseType responseType() const { return ResponseType::Heartbeat; }
};

// ClusterInfoResponse
// returns detailed cluster information
class ClusterInfoResponse : public PluginResponse
{
public:
   ClusterInfoResponse(const core::json::Object& json);
   ResponseType responseType() const { return ResponseType::ClusterInfoResponse; }

private:
   // no information is deserialized, but simply
   // kept in the json object as no internal consumer cares about the data
   // contained within this response type
};

typedef boost::function<void(const ClusterInfoResponse&)> ClusterInfoResponseHandler;

// JobStateResponse
// returns the current state for the specified job
class JobStateResponse : public PluginResponse
{
public:
   JobStateResponse(const core::json::Object& json);
   ResponseType responseType() const { return ResponseType::JobStateResponse; }

private:
   std::string jobId_;
   std::string jobName_;
   std::string status_;
   int exitCode_;
};

typedef boost::function<void(const JobStateResponse&)> JobStateResponseHandler;

// JobStatusResponse
// returns the status for the specified jobs matching the desired criteria
// will return multiple responses until streaming is canceled
class JobStatusResponse : public PluginResponse
{
public:
   JobStatusResponse(const core::json::Object& json);
   ResponseType responseType() const { return ResponseType::JobStatusResponse; }

private:
   std::string jobId_;
   std::string jobName_;
   std::string status_;
};

typedef boost::function<void(const JobStatusResponse&)> JobStatusResponseHandler;


// JobControlResponse
// returns whether or not a JobControlRequest was successfully delivered to the underlying cluster
// this does not return whether or not the operation completed successfully, as that is all asynchronous
// it is recommended to stream updates for the job in question to ensure the actual control
// command completed successfully
class JobControlResponse : public PluginResponse
{
public:
   JobControlResponse(const core::json::Object& json);
   ResponseType responseType() const { return ResponseType::JobControlResponse; }

private:
   bool success_;
   std::string errorMessage_;
};

typedef boost::function<void(const JobControlResponse&)> JobControlResponseHandler;


// JobOutputResponse
// returns the next chunk of output from the job specified in the request
class JobOutputResponse : public PluginResponse
{
public:
   JobOutputResponse(const core::json::Object& json);
   ResponseType responseType() const { return ResponseType::JobOutputResponse; }

private:
   std::string output_;
   bool complete_;
};

typedef boost::function<void(const JobOutputResponse&)> JobOutputResponseHandler;

// JobResourceUtilizationResponse
// returns the latest snapshot of a job's resource utilization
class JobResourceUtilizationResponse : public PluginResponse
{
public:
   JobResourceUtilizationResponse(const core::json::Object& json);
   ResponseType responseType() const { return ResponseType::JobResourceUtilizationResponse; }

private:
   // no information is deserialized, but simply
   // kept in the json object as no internal consumer cares about the data
   // contained within this response type
};

typedef boost::function<void(const JobResourceUtilizationResponse&)> JobResourceUtilizationResponseHandler;

} // namespace plugins
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_PLUGINS_PLUGIN_RESPONSE_HPP

