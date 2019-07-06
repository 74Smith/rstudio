/*
 * PluginResponse.cpp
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

#include <launcher/plugins/PluginResponse.hpp>

#include <boost/foreach.hpp>

#include <core/json/RapidJsonRpc.hpp>
#include <core/SafeConvert.hpp>

#include <launcher/LauncherVersion.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

using namespace rstudio::core;
namespace json = rapid_json;

PluginResponse::PluginResponse(int messageType, uint64_t requestId, uint64_t responseId) :
   requestId(requestId), responseId(responseId)
{
   messageType_ = messageType;

   data["messageType"] = messageType_;
   data["requestId"] = requestId;
   data["responseId"] = responseId;
}

PluginResponse::PluginResponse(const json::Object& json)
{
   data = json;

   Error error = json::readObject(data,
                                  "messageType", &messageType_,
                                  "responseId", &responseId);

   Error optionalError = json::getOptionalParam(data, "requestId", (uint64_t)0, &requestId);

   if (error || optionalError)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

boost::shared_ptr<PluginResponse> PluginResponse::fromJson(const json::Object& json)
{
   int messageType = 0;

   Error error = json::readObject(json, "messageType", &messageType);
   if (error)
   {
      LOG_ERROR(error);
      return boost::shared_ptr<PluginResponse>();
   }

   switch (messageType)
   {
      case ResponseType::ErrorResponse:
         return boost::shared_ptr<PluginResponse>(new ErrorResponse(json));
      case ResponseType::Heartbeat:
         return boost::shared_ptr<PluginResponse>(new HeartbeatResponse(json));
      case ResponseType::BootstrapResponse:
         return boost::shared_ptr<PluginResponse>(new BootstrapResponse(json));
      case ResponseType::ClusterInfoResponse:
         return boost::shared_ptr<PluginResponse>(new ClusterInfoResponse(json));
      case ResponseType::JobStateResponse:
         return boost::shared_ptr<PluginResponse>(new JobStateResponse(json));
      case ResponseType::JobStatusResponse:
         return boost::shared_ptr<PluginResponse>(new JobStatusResponse(json));
      case ResponseType::JobControlResponse:
         return boost::shared_ptr<PluginResponse>(new JobControlResponse(json));
      case ResponseType::JobOutputResponse:
         return boost::shared_ptr<PluginResponse>(new JobOutputResponse(json));
      case ResponseType::JobResourceUtilizationResponse:
         return boost::shared_ptr<PluginResponse>(new JobResourceUtilizationResponse(json));
      case ResponseType::JobNetworkResponse:
         return boost::shared_ptr<PluginResponse>(new JobNetworkResponse(json));
      case ResponseType::VersionResponse:
         return boost::shared_ptr<PluginResponse>(new VersionResponse(json));
      default:
         LOG_ERROR_MESSAGE("Invalid message type received: " +
                           safe_convert::numberToString<int>(messageType));
         return boost::shared_ptr<PluginResponse>();
   }
}

ErrorResponse::ErrorResponse(uint64_t requestId, uint64_t responseId,
                             int errorCode, const std::string& message) :
   PluginResponse(ResponseType::ErrorResponse, requestId, responseId),
   errorCode(errorCode), errorMessage(message)
{
   data["errorCode"] = errorCode;
   data["errorMessage"] = errorMessage;
}

ErrorResponse::ErrorResponse(const json::Object& json) :
   PluginResponse(json)
{
   Error error = json::readObject(data,
                                  "errorCode", &errorCode,
                                  "errorMessage", &errorMessage);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

HeartbeatResponse::HeartbeatResponse() : PluginResponse(ResponseType::Heartbeat)
{
}

HeartbeatResponse::HeartbeatResponse(const json::Object& json) :
   PluginResponse() // do not pass json to base as heartbeat is a special case that misses "required" fields
{
   data = json;

   Error error = json::readObject(data,
                                  "messageType", &messageType_);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

ClusterInfoResponse::ClusterInfoResponse(uint64_t requestId, uint64_t responseId, bool supportsContainers,
                                         const json::Array& queues, const json::Array& config,
                                         const json::Array& resourceLimits,
                                         const json::Array& placementConstraints) :
   PluginResponse(ResponseType::ClusterInfoResponse, requestId, responseId)
{
   data["supportsContainers"] = supportsContainers;
   data["queues"] = queues;
   data["config"] = config;
   data["resourceLimits"] = resourceLimits;
   data["placementConstraints"] = placementConstraints;
}

ClusterInfoResponse::ClusterInfoResponse(uint64_t requestId, uint64_t responseId, bool supportsContainers,
                                         const json::Array& queues, const json::Array& config,
                                         const json::Array& resourceLimits,
                                         const json::Array& containerImages,
                                         const std::string& defaultImage,
                                         bool allowUnknownImages,
                                         const json::Array& placementConstraints) :
   PluginResponse(ResponseType::ClusterInfoResponse, requestId, responseId)
{
   data["supportsContainers"] = supportsContainers;

   if (!queues.empty())
      data["queues"] = queues;

   data["config"] = config;
   data["resourceLimits"] = resourceLimits;
   data["placementConstraints"] = placementConstraints;

   if (!containerImages.empty())
      data["images"] = containerImages;

   if (!defaultImage.empty())
      data["defaultImage"] = defaultImage;

   data["allowUnknownImages"] = allowUnknownImages;
}

ClusterInfoResponse::ClusterInfoResponse(const json::Object& json) :
   PluginResponse(json)
{
}

BootstrapResponse::BootstrapResponse(uint64_t requestId, uint64_t responseId) :
   PluginResponse(ResponseType::BootstrapResponse, requestId, responseId)
{
}

BootstrapResponse::BootstrapResponse(const json::Object& json) :
   PluginResponse(json)
{
}

Job::Job(const json::Object& json)
{
   // ensure the job id is present - it MUST always be present
   // even if fields have been filtered
   Error error = json::readObject(json,
                                  "id", &jobId);
   if (error)
   {
      LOG_ERROR(error);
      valid = false;
      return;
   }

   valid = true;
}

JobStateResponse::JobStateResponse(uint64_t requestId, uint64_t responseId, const json::Object& job) :
   PluginResponse(ResponseType::JobStateResponse, requestId, responseId)
{
   jobsJson.push_back(job);
   data["jobs"] = jobsJson;
}

JobStateResponse::JobStateResponse(uint64_t requestId, uint64_t responseId, const json::Array& jobs) :
   PluginResponse(ResponseType::JobStateResponse, requestId, responseId)
{
   jobsJson = jobs;
   data["jobs"] = jobsJson;
}

JobStateResponse::JobStateResponse(const json::Object& json) :
   PluginResponse(json)
{
   Error error = json::readObject(data,
                                  "jobs", &jobsJson);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }

   BOOST_FOREACH(const json::Value& val, jobsJson)
   {
      if (val.type() != json::ObjectType)
      {
         LOG_ERROR_MESSAGE("Received invalid job object array");
         isValid_ = false;
         return;
      }

      json::Object jobJson = val.get_obj();
      Job job(jobJson);

      if (!job.valid) return;

      jobs.push_back(job);
   }
}

MultiStreamResponse::MultiStreamResponse(const json::Object &json) :
   PluginResponse(json)
{
   json::Array streamSequences;

   Error error = json::readObject(data,
                                  "sequences", &streamSequences);

   // parse out stream sequences
   BOOST_FOREACH(const json::Value& val, streamSequences)
   {
      if (val.type() != json::ObjectType)
      {
         LOG_ERROR_MESSAGE("Received invalid stream sequence object");
         isValid_ = false;
         return;
      }

      json::Object seq = val.get_obj();
      StreamSequence sseq;

      error = json::readObject(seq,
                               "requestId", &sseq.requestId,
                               "seqId", &sseq.seqId);
      if (error)
      {
         LOG_ERROR(error);
         isValid_ = false;
         return;
      }

      sequences.push_back(sseq);
   }
}

MultiStreamResponse::
MultiStreamResponse(int messageType, uint64_t responseId, const std::vector<StreamSequence> &sequences) :
   PluginResponse(messageType, 0, responseId), sequences(sequences)
{
   json::Array sequenceArray;
   for (const StreamSequence& sequence : sequences)
   {
      json::Object sequenceObj;
      sequenceObj["seqId"] = sequence.seqId;
      sequenceObj["requestId"] = sequence.requestId;
      sequenceArray.push_back(sequenceObj);
   }

   data["sequences"] = sequenceArray;
}

JobStatusResponse::JobStatusResponse(const json::Object& json) :
   MultiStreamResponse(json)
{
   Error error = json::readObject(data,
                                  "id", &jobId,
                                  "name", &jobName,
                                  "status", &status);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }
}

JobStatusResponse::JobStatusResponse(uint64_t responseId,
                                     const std::vector<StreamSequence>& sequences,
                                     const json::Object& jobStatusJson) :
   MultiStreamResponse(ResponseType::JobStatusResponse, responseId, sequences)
{
   // merge json object containing sequences with status object
   for (const auto& pair : jobStatusJson)
   {
      data.insert(pair);
   }
}

JobControlResponse::JobControlResponse(const json::Object& json) :
   PluginResponse(json)
{
   Error error = json::readObject(data,
                                  "statusMessage", &statusMessage,
                                  "operationComplete", &operationComplete);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobControlResponse::JobControlResponse(uint64_t requestId, uint64_t responseId,
                                       const std::string& statusMessage, bool complete) :
   PluginResponse(ResponseType::JobControlResponse, requestId, responseId),
   statusMessage(statusMessage), operationComplete(complete)
{
   data["statusMessage"] = statusMessage;
   data["operationComplete"] = complete;
}

JobOutputResponse::JobOutputResponse(const json::Object& json) :
   PluginResponse(json)
{
   Error error = json::readObject(data,
                                  "seqId", &seqId,
                                  "complete", &complete);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }

   Error optionalError = json::getOptionalParam(data, "output", std::string(), &output);
   if (optionalError)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }

   optionalError = json::getOptionalParam(data, "outputType", std::string(), &outputType);
   if (optionalError)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobOutputResponse::JobOutputResponse(uint64_t requestId, uint64_t responseId, const json::Object& output,
                                     bool complete) :
   PluginResponse(ResponseType::JobOutputResponse, requestId, responseId),
   complete(complete)
{
   data["complete"] = complete;

   // merge output json into encapsulating payload
   for (const auto& pair : output)
   {
      data.insert(pair);
   }
}

JobResourceUtilizationResponse::JobResourceUtilizationResponse(uint64_t responseId, bool complete,
                                                               const std::vector<StreamSequence>& sequences,
                                                               const json::Object &resourcesJson) :
   MultiStreamResponse(ResponseType::JobResourceUtilizationResponse, responseId, sequences),
   complete(complete)
{
   data["complete"] = complete;

   // merge json object containing sequences with resources json object
   for (const auto& pair : resourcesJson)
   {
      data.insert(pair);
   }
}

JobResourceUtilizationResponse::JobResourceUtilizationResponse(const json::Object& json) :
   MultiStreamResponse(json)
{
   Error error = json::readObject(data,
                                  "complete", &complete);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobNetworkResponse::JobNetworkResponse(const json::Object& json) :
   PluginResponse(json)
{
   json::Array ipAddrs;
   Error error = json::readObject(data,
                                  "ipAddresses", &ipAddrs,
                                  "host", &host);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }

   for (const json::Value& val : ipAddrs)
   {
      if (val.type() != json::StringType)
      {
         LOG_ERROR(Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION));
         isValid_ = false;
         return;
      }
   }

   if (!json::fillVectorString(ipAddrs, &ipAddresses))
   {
      LOG_ERROR(Error(core::json::errc::ParamInvalid, ERROR_LOCATION));
      isValid_ = false;
   }
}

JobNetworkResponse::JobNetworkResponse(uint64_t requestId, uint64_t responseId,
                                       const std::string& host, const std::vector<std::string>& ipAddrs) :
   PluginResponse(ResponseType::JobNetworkResponse, requestId, responseId),
   host(host), ipAddresses(ipAddrs)
{
   data["host"] = host;
   data["ipAddresses"] = json::toJsonArray(ipAddrs);
}

VersionResponse::VersionResponse(const json::Object& json) :
   PluginResponse(json)
{
   json::Object version;
   Error error = json::readObject(json, "version", &version);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }

   error = json::readObject(version, "major", &majorVersion);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }

   error = json::readObject(version, "minor", &minorVersion);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }

   error = json::readObject(version, "patch", &patch);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

VersionResponse::VersionResponse(uint64_t requestId, uint64_t responseId) :
   PluginResponse(ResponseType::VersionResponse, requestId, responseId),
   majorVersion(version::kPluginApiVersionMajor),
   minorVersion(version::kPluginApiVersionMinor),
   patch(version::kPluginApiVersionPatch)
{
   json::Object version;
   version["major"] = majorVersion;
   version["minor"] = minorVersion;
   version["patch"] = patch;

   data["version"] = version;
}

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio
