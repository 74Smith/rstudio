/*
 * PluginRequest.cpp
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

#include <launcher/plugins/PluginRequest.hpp>

#include <boost/shared_ptr.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/Log.hpp>

#include <shared_core/SafeConvert.hpp>

#include <launcher/LauncherVersion.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

using namespace core;

const NameToValueMap JobOperation::nameToValue =
{
   {"suspend", Suspend},
   {"resume", Resume},
   {"stop", Stop},
   {"kill", Kill},
   {"cancel", Cancel}
};

const ValueToNameMap JobOperation::valueToName =
{
   {Suspend, "suspend"},
   {Resume, "resume"},
   {Stop, "stop"},
   {Kill, "kill"},
   {Cancel, "cancel"}
};

const NameToValueMap JobOutputType::nameToValue =
{
   {"stdout", Stdout},
   {"stderr", Stderr},
   {"both", Both}
};

const ValueToNameMap JobOutputType::valueToName =
{
   {Stdout, "stdout"},
   {Stderr, "stderr"},
   {Both, "both"}
};

PluginRequest::PluginRequest(int messageType,
                             uint64_t requestId,
                             const std::string& requestUsername,
                             const std::string& username) :
   requestId(requestId),
   requestUsername(requestUsername),
   username(username)
{
   messageType_ = messageType;
   data["messageType"] = messageType;
   data["requestId"] = requestId;
   if (!requestUsername.empty())
      data["requestUsername"] = requestUsername;
   if (!username.empty())
      data["username"] = username;
}

PluginRequest::PluginRequest(const json::Object& json)
{
   data = json;

   Error error = json::readObject(data,
                                  "messageType", &messageType_,
                                  "requestId", &requestId);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }

   error = json::getOptionalParam(json, "username", std::string(), &username);
   if (error)
   {
      isValid_ = false;
      return;
   }

   error = json::getOptionalParam(json, "requestUsername", std::string(), &requestUsername);
   if (error)
   {
      isValid_ = false;
      return;
   }
}

boost::shared_ptr<PluginRequest> PluginRequest::fromJson(const json::Object& json)
{
   int messageType = 0;

   Error error = json::readObject(json, "messageType", &messageType);
   if (error)
   {
      LOG_ERROR(error);
      return boost::shared_ptr<PluginRequest>();
   }

   switch (messageType)
   {
      case static_cast<int>(RequestType::Heartbeat):
         return boost::shared_ptr<PluginRequest>(new HeartbeatRequest(json));
      case static_cast<int>(RequestType::BootstrapRequest):
         return boost::shared_ptr<PluginRequest>(new BootstrapRequest(json));
      case static_cast<int>(RequestType::JobControlRequest):
         return boost::shared_ptr<PluginRequest>(new JobControlRequest(json));
      case static_cast<int>(RequestType::JobOutputRequest):
         return boost::shared_ptr<PluginRequest>(new JobOutputRequest(json));
      case static_cast<int>(RequestType::JobResourceUtilizationRequest):
         return boost::shared_ptr<PluginRequest>(new JobResourceUtilizationRequest(json));
      case static_cast<int>(RequestType::JobStateRequest):
         return boost::shared_ptr<PluginRequest>(new JobStateRequest(json));
      case static_cast<int>(RequestType::JobStatusRequest):
         return boost::shared_ptr<PluginRequest>(new JobStatusRequest(json));
      case static_cast<int>(RequestType::SubmitJobRequest):
         return boost::shared_ptr<PluginRequest>(new SubmitJobRequest(json));
      case static_cast<int>(RequestType::JobNetworkRequest):
         return boost::shared_ptr<JobNetworkRequest>(new JobNetworkRequest(json));
      case static_cast<int>(RequestType::ClusterInfoRequest):
         return boost::shared_ptr<PluginRequest>(new ClusterInfoRequest(json));
      default:
         LOG_ERROR_MESSAGE("Invalid message type received: " +
                           safe_convert::numberToString<int>(messageType));
         return boost::shared_ptr<PluginRequest>();
   }
}

HeartbeatRequest::HeartbeatRequest() :
   PluginRequest(RequestType::Heartbeat, 0, "", "")
{
}

HeartbeatRequest::HeartbeatRequest(const json::Object& json) :
   PluginRequest(json)
{
}

BootstrapRequest::BootstrapRequest():
   PluginRequest(RequestType::BootstrapRequest, 0, "", ""),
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

BootstrapRequest::BootstrapRequest(const json::Object& json):
   PluginRequest(json)
{
   json::Object versionObj;
   Error error = json::readObject(data, "version", &versionObj);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }

   error = json::readObject(versionObj,
                            "major", &majorVersion,
                            "minor", &minorVersion,
                            "patch", &patch);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

ClusterInfoRequest::ClusterInfoRequest(uint64_t requestId,
                                       const std::string& requestUsername,
                                       const std::string& username):
   PluginRequest(RequestType::ClusterInfoRequest, requestId, requestUsername, username)
{
}

ClusterInfoRequest::ClusterInfoRequest(const json::Object& json):
   PluginRequest(json)
{
}

SubmitJobRequest::SubmitJobRequest(uint64_t requestId,
                                   const std::string& requestUsername,
                                   const std::string& username,
                                   const json::Object& job) :
   PluginRequest(RequestType::SubmitJobRequest, requestId, requestUsername, username),
   job(job)
{
   data["job"] = job;
}

SubmitJobRequest::SubmitJobRequest(const json::Object& json) :
   PluginRequest(json)
{
   Error error = json::readObject(json, "job", &job);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
   }
}

JobStateRequest::JobStateRequest(uint64_t requestId,
                                 const std::string& requestUsername,
                                 const std::string& username,
                                 const std::string& encodedJobId,
                                 const std::string& jobId,
                                 const boost::optional<std::set<std::string> >& fields,
                                 const boost::optional<std::vector<std::string> >& tags,
                                 const boost::optional<std::string>& startTime,
                                 const boost::optional<std::string>& endTime,
                                 const boost::optional<std::vector<std::string> >& statuses) :
   PluginRequest(RequestType::JobStateRequest, requestId, requestUsername, username),
   encodedJobId(encodedJobId), jobId(jobId), fields(fields), tags(tags), startTime(startTime), endTime(endTime), statuses(statuses)
{
   data["encodedJobId"] = encodedJobId;
   data["jobId"] = jobId;

   if (fields)
   {
      json::Array fieldsArray = json::toJsonArray(fields.get());
      data["fields"] = fieldsArray;
   }

   if (tags)
   {
      json::Array tagsArray = json::toJsonArray(tags.get());
      data["tags"] = tagsArray;
   }

   if (startTime)
      data["startTime"] = startTime.get();
   if (endTime)
      data["endTime"] = endTime.get();

   if (statuses)
   {
      json::Array statusesArray = json::toJsonArray(statuses.get());
      data["statuses"] = statusesArray;
   }
}

JobStateRequest::JobStateRequest(const json::Object& json) :
   PluginRequest(json)
{
   Error error = json::readObject(json, "encodedJobId", &encodedJobId, "jobId", &jobId);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }

   json::Array fieldsJson;
   error = json::getOptionalParam(json, "fields", json::Array(), &fieldsJson);
   if (error)
   {
      isValid_ = false;
      return;
   }

   if (!fieldsJson.isEmpty())
   {
      fields = std::set<std::string>();
      fieldsJson.toSetString(fields.get());
   }

   json::Array tagsJson;
   error = json::getOptionalParam(json, "tags", json::Array(), &tagsJson);
   if (error)
   {
      isValid_ = false;
      return;
   }

   if (!tagsJson.isEmpty())
   {
      tags = std::vector<std::string>();
      tagsJson.toVectorString(tags.get());
   }

   std::string st;
   error = json::getOptionalParam(json, "startTime", std::string(), &st);
   if (error)
   {
      isValid_ = false;
      return;
   }

   if (!st.empty())
      startTime = st;

   std::string et;
   error = json::getOptionalParam(json, "endTime", std::string(), &et);
   if (error)
   {
      isValid_ = false;
      return;
   }

   if (!et.empty())
      endTime = et;

   json::Array statusesJson;
   error = json::getOptionalParam(json, "statuses", json::Array(), &statusesJson);
   if (error)
   {
      isValid_ = false;
      return;
   }

   if (!statusesJson.isEmpty())
   {
      std::vector<std::string> statusesTemp;
      statusesJson.toVectorString(statusesTemp);
      statuses = statusesTemp;
   }
}

JobStatusRequest::JobStatusRequest(uint64_t requestId,
                                   const std::string& requestUsername,
                                   const std::string& username,
                                   const std::string& encodedJobId,
                                   const std::string& jobId,
                                   bool cancel) :
   PluginRequest(RequestType::JobStatusRequest, requestId, requestUsername, username),
   encodedJobId(encodedJobId), jobId(jobId), cancel(cancel)
{
   data["encodedJobId"] = encodedJobId;
   data["jobId"] = jobId;
   data["cancel"] = cancel;
}

JobStatusRequest::JobStatusRequest(const json::Object& json) :
   PluginRequest(json)
{
   Error error = json::readObject(json, "encodedJobId", &encodedJobId, "jobId", &jobId, "cancel", &cancel);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }
}

JobControlRequest::JobControlRequest(uint64_t requestId,
                                     const std::string& requestUsername,
                                     const std::string& username,
                                     const std::string& encodedJobId,
                                     const std::string& jobId,
                                     int operation) :
   PluginRequest(RequestType::JobControlRequest, requestId, requestUsername, username),
   encodedJobId(encodedJobId), jobId(jobId), operation(operation)
{
   data["encodedJobId"] = encodedJobId;
   data["jobId"] = jobId;
   data["operation"] = operation;
}

JobControlRequest::JobControlRequest(const json::Object& json) :
   PluginRequest(json)
{
   Error error = json::readObject(json, "encodedJobId", &encodedJobId, "jobId", &jobId, "operation", &operation);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }
}

JobOutputRequest::JobOutputRequest(uint64_t requestId,
                                   const std::string& requestUsername,
                                   const std::string& username,
                                   const std::string& encodedJobId,
                                   const std::string& jobId,
                                   bool cancel) :
   PluginRequest(RequestType::JobOutputRequest, requestId, requestUsername, username),
   encodedJobId(encodedJobId), jobId(jobId), cancel(cancel)
{
   data["encodedJobId"] = encodedJobId;
   data["jobId"] = jobId;
   data["cancel"] = cancel;
}

JobOutputRequest::JobOutputRequest(uint64_t requestId,
                                   const std::string& requestUsername,
                                   const std::string& username,
                                   const std::string& encodedJobId,
                                   const std::string& jobId,
                                   int outType) :
   JobOutputRequest(requestId, requestUsername, username, encodedJobId, jobId, false)
{
   outputType = outType;
   data["outputType"] = outputType;
}

JobOutputRequest::JobOutputRequest(const json::Object& json) :
   PluginRequest(json)
{
   Error error = json::readObject(json, "encodedJobId", &encodedJobId, "jobId", &jobId, "cancel", &cancel);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }

   error = json::getOptionalParam(json, "outputType", (int)JobOutputType::Both, &outputType);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }
}

JobResourceUtilizationRequest::JobResourceUtilizationRequest(uint64_t requestId,
                                                             const std::string& requestUsername,
                                                             const std::string& username,
                                                             const std::string& encodedJobId,
                                                             const std::string& jobId,
                                                             bool cancel) :
   PluginRequest(RequestType::JobResourceUtilizationRequest, requestId, requestUsername, username),
   encodedJobId(encodedJobId), jobId(jobId), cancel(cancel)
{
   data["encodedJobId"] = encodedJobId;
   data["jobId"] = jobId;
   data["cancel"] = cancel;
}

JobResourceUtilizationRequest::JobResourceUtilizationRequest(const json::Object& json) :
   PluginRequest(json)
{
   Error error = json::readObject(json, "encodedJobId", &encodedJobId, "jobId", &jobId, "cancel", &cancel);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }
}

JobNetworkRequest::JobNetworkRequest(uint64_t requestId,
                                     const std::string& requestUsername,
                                     const std::string& username,
                                     const std::string& encodedJobId,
                                     const std::string& jobId) :
   PluginRequest(RequestType::JobNetworkRequest, requestId, requestUsername, username),
   encodedJobId(encodedJobId), jobId(jobId)
{
   data["encodedJobId"] = encodedJobId;
   data["jobId"] = jobId;
}

JobNetworkRequest::JobNetworkRequest(const json::Object& json) :
   PluginRequest(json)
{
   Error error = json::readObject(json, "encodedJobId", &encodedJobId, "jobId", &jobId);
   if (error)
   {
      LOG_ERROR(error);
      isValid_ = false;
      return;
   }
}


} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

