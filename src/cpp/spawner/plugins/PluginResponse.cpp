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

PluginResponse::PluginResponse(const core::json::Object& json) : data_(json)
{
   core::Error error = core::json::readObject(data_,
                                              "type", &type_,
                                              "requestId", &requestId_,
                                              "responseId", &responseId_);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
   else
      isValid_ = true && isCorrectType();
}

boost::shared_ptr<PluginResponse> PluginResponse::fromJson(const core::json::Object& json)
{
   uint64_t type = 0;

   core::Error error = core::json::readObject(json, "type", &type);
   if (error)
   {
      LOG_ERROR(error);
      return boost::shared_ptr<PluginResponse>();
   }

   switch (type)
   {
      case static_cast<uint64_t>(ResponseType::Heartbeat):
         return boost::shared_ptr<PluginResponse>(new HeartbeatResponse(json));
      case static_cast<uint64_t>(ResponseType::ClusterInfoResponse):
         return boost::shared_ptr<PluginResponse>(new ClusterInfoResponse(json));
      case static_cast<uint64_t>(ResponseType::JobStateResponse):
         return boost::shared_ptr<PluginResponse>(new JobStateResponse(json));
      case static_cast<uint64_t>(ResponseType::JobStatusResponse):
         return boost::shared_ptr<PluginResponse>(new JobStatusResponse(json));
      case static_cast<uint64_t>(ResponseType::JobControlResponse):
         return boost::shared_ptr<PluginResponse>(new JobControlResponse(json));
      case static_cast<uint64_t>(ResponseType::JobOutputResponse):
         return boost::shared_ptr<PluginResponse>(new JobOutputResponse(json));
      case static_cast<uint64_t>(ResponseType::JobResourceUtilizationResponse):
         return boost::shared_ptr<PluginResponse>(new JobResourceUtilizationResponse(json));
      default:
         LOG_ERROR_MESSAGE("Invalid message type received: " +
                           core::safe_convert::numberToString<uint64_t>(type));
         return boost::shared_ptr<PluginResponse>();
   }
}

bool PluginResponse::isCorrectType() const
{
   uint64_t type = static_cast<uint64_t>(responseType());
   if (type != type_)
   {
      LOG_ERROR_MESSAGE("Attempted to construct message of type " +
                        core::safe_convert::numberToString<uint64_t>(type) +
                        " from message type: " +
                        core::safe_convert::numberToString<uint64_t>(type_));
      return false;
   }

   return true;
}

HeartbeatResponse::HeartbeatResponse(const core::json::Object& json)
{
   core::Error error = core::json::readObject(data_,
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
   core::Error error = core::json::readObject(data_,
                                              "id", &jobId_,
                                              "name", &jobName_,
                                              "status", &status_,
                                              "exitCode", &exitCode_);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobStatusResponse::JobStatusResponse(const core::json::Object& json) :
   PluginResponse(json)
{
   core::Error error = core::json::readObject(data_,
                                              "id", &jobId_,
                                              "name", &jobName_,
                                              "status", &status_);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobControlResponse::JobControlResponse(const core::json::Object& json) :
   PluginResponse(json)
{
   core::Error error = core::json::readObject(data_,
                                              "success", &success_,
                                              "errorMessage", &errorMessage_);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobOutputResponse::JobOutputResponse(const core::json::Object& json) :
   PluginResponse(json)
{
   core::Error error = core::json::readObject(data_,
                                              "output", &output_,
                                              "complete", &complete_);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobResourceUtilizationResponse::JobResourceUtilizationResponse(const core::json::Object& json) :
   PluginResponse(json)
{
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio
