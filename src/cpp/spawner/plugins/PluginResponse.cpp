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

#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>

#include <spawner/plugins/PluginResponse.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

PluginResponse::PluginResponse(const core::json::Object& json) :
   data(json), isCorrectType_(boost::indeterminate)
{
   core::Error error = core::json::readObject(data,
                                              "type", &type_,
                                              "requestId", &requestId,
                                              "responseId", &responseId);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
   else
      isValid_ = true;
}

boost::shared_ptr<PluginResponse> PluginResponse::fromJson(const core::json::Object& json)
{
   int type = 0;

   core::Error error = core::json::readObject(json, "type", &type);
   if (error)
   {
      LOG_ERROR(error);
      return boost::shared_ptr<PluginResponse>();
   }

   switch (type)
   {
      case static_cast<int>(ResponseType::Heartbeat):
         return boost::shared_ptr<PluginResponse>(new HeartbeatResponse(json));
      case static_cast<int>(ResponseType::ClusterInfoResponse):
         return boost::shared_ptr<PluginResponse>(new ClusterInfoResponse(json));
      case static_cast<int>(ResponseType::JobStateResponse):
         return boost::shared_ptr<PluginResponse>(new JobStateResponse(json));
      case static_cast<int>(ResponseType::JobStatusResponse):
         return boost::shared_ptr<PluginResponse>(new JobStatusResponse(json));
      case static_cast<int>(ResponseType::JobControlResponse):
         return boost::shared_ptr<PluginResponse>(new JobControlResponse(json));
      case static_cast<int>(ResponseType::JobOutputResponse):
         return boost::shared_ptr<PluginResponse>(new JobOutputResponse(json));
      case static_cast<int>(ResponseType::JobResourceUtilizationResponse):
         return boost::shared_ptr<PluginResponse>(new JobResourceUtilizationResponse(json));
      default:
         LOG_ERROR_MESSAGE("Invalid message type received: " +
                           core::safe_convert::numberToString<int>(type));
         return boost::shared_ptr<PluginResponse>();
   }
}

bool PluginResponse::isValid()
{
   if (boost::indeterminate(isCorrectType_))
      isCorrectType_ = isCorrectType();

   return isValid_ && isCorrectType_;
}

bool PluginResponse::isCorrectType() const
{
   int type = static_cast<int>(responseType());
   if (type != type_)
   {
      LOG_ERROR_MESSAGE("Attempted to construct message of type " +
                        core::safe_convert::numberToString<int>(type) +
                        " from message type: " +
                        core::safe_convert::numberToString<int>(type_));
      return false;
   }

   return true;
}

ErrorResponse::ErrorResponse(ResponseError error, const std::string& message) :
   errorCode(error), errorMessage(message)
{
   requestId = 0;
   responseId = 0;
   type_ = static_cast<int>(ResponseType::ErrorResponse);
   isValid_ = true;
}

ErrorResponse::ErrorResponse(const core::json::Object& json) :
   PluginResponse(json)
{
   int err = -1;
   core::Error error = core::json::readObject(data,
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

HeartbeatResponse::HeartbeatResponse(const core::json::Object& json) :
   PluginResponse()
{
   data = json;

   core::Error error = core::json::readObject(data,
                                              "type", &type_);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

ClusterInfoResponse::ClusterInfoResponse(const core::json::Object& json) :
   PluginResponse(json)
{
}

JobStateResponse::JobStateResponse(const core::json::Object& json) :
   PluginResponse(json)
{
   core::Error error = core::json::readObject(data,
                                              "id", &jobId,
                                              "name", &jobName,
                                              "status", &status,
                                              "exitCode", &exitCode);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobStatusResponse::JobStatusResponse(const core::json::Object& json) :
   PluginResponse()
{
   data = json;

   core::Error error = core::json::readObject(data,
                                              "id", &jobId,
                                              "name", &jobName,
                                              "status", &status,
                                              "type", &type_,
                                              "responseId", &responseId,
                                              "requestIds", &requestIds);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobControlResponse::JobControlResponse(const core::json::Object& json) :
   PluginResponse(json)
{
   core::Error error = core::json::readObject(data,
                                              "statusMessage", &statusMessage);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobOutputResponse::JobOutputResponse(const core::json::Object& json) :
   PluginResponse(json)
{
   core::Error error = core::json::readObject(data,
                                              "output", &output,
                                              "complete", &complete);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobResourceUtilizationResponse::JobResourceUtilizationResponse(const core::json::Object& json) :
   PluginResponse(json)
{
   core::Error error = core::json::readObject(data,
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
