/*
 * PluginResponse.cpp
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

#include <boost/foreach.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>

#include <spawner/plugins/PluginResponse.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

using namespace rstudio::core;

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
                                  "requestId", &requestId,
                                  "responseId", &responseId);
   if (error)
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
      default:
         LOG_ERROR_MESSAGE("Invalid message type received: " +
                           safe_convert::numberToString<int>(messageType));
         return boost::shared_ptr<PluginResponse>();
   }
}

ErrorResponse::ErrorResponse(uint64_t requestId, uint64_t responseId,
                             ResponseError error, const std::string& message) :
   PluginResponse(ResponseType::ErrorResponse, requestId, responseId),
   errorCode(error), errorMessage(message)
{
   data["errorCode"] = static_cast<int>(errorCode);
   data["errorMessage"] = errorMessage;
}

ErrorResponse::ErrorResponse(const json::Object& json) :
   PluginResponse(json)
{
   int err = -1;
   Error error = json::readObject(data,
                                  "errorCode", &err,
                                  "errorMessage", &errorMessage);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }

   switch (err)
   {
      case static_cast<int>(ResponseError::RequestNotSupported):
         errorCode = ResponseError::RequestNotSupported;
      case static_cast<int>(ResponseError::JobNotFound):
         errorCode = ResponseError::JobNotFound;
      default:
         errorCode = ResponseError::UnknownError;
   }
}

HeartbeatResponse::HeartbeatResponse() : PluginResponse(ResponseType::Heartbeat)
{
}

HeartbeatResponse::HeartbeatResponse(const json::Object& json) :
   PluginResponse()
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
                                         const core::json::Array& queues, const core::json::Array& config,
                                         const core::json::Array& resourceLimits) :
   PluginResponse(ResponseType::ClusterInfoResponse, requestId, responseId)
{
   data["supportsContainers"] = supportsContainers;
   data["queues"] = queues;
   data["config"] = config;
   data["resourceLimits"] = resourceLimits;
}

ClusterInfoResponse::ClusterInfoResponse(const json::Object& json) :
   PluginResponse(json)
{
}

Job::Job(const json::Object& json)
{
   Error error = json::readObject(json,
                                  "id", &jobId,
                                  "name", &jobName,
                                  "status", &status,
                                  "exitCode", &exitCode);
   if (error)
   {
      LOG_ERROR(error);
      valid = false;
      return;
   }

   valid = true;
}

JobStateResponse::JobStateResponse(uint64_t requestId, uint64_t responseId, const core::json::Object& job) :
   PluginResponse(ResponseType::JobStateResponse, requestId, responseId)
{
   jobsJson.push_back(job);
   data["jobs"] = jobsJson;
}

JobStateResponse::JobStateResponse(uint64_t requestId, uint64_t responseId, const core::json::Array& jobs) :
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

JobStatusResponse::JobStatusResponse(const json::Object& json) :
   PluginResponse()
{
   data = json;

   json::Array streamSequences;
   Error error = json::readObject(data,
                                  "id", &jobId,
                                  "name", &jobName,
                                  "status", &status,
                                  "messageType", &messageType_,
                                  "responseId", &responseId,
                                  "sequences", &streamSequences);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }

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

JobControlResponse::JobControlResponse(const json::Object& json) :
   PluginResponse(json)
{
   Error error = json::readObject(data,
                                  "statusMessage", &statusMessage);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobOutputResponse::JobOutputResponse(const json::Object& json) :
   PluginResponse(json)
{
   Error error = json::readObject(data,
                                  "seqId", &seqId,
                                  "output", &output,
                                  "complete", &complete);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobResourceUtilizationResponse::JobResourceUtilizationResponse(const json::Object& json) :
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
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio
