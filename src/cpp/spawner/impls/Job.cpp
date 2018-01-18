/*
 * Job.cpp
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

#include <core/DateTime.hpp>

#include <impls/Job.hpp>

namespace rstudio {
namespace spawner {
namespace impls {

using namespace core;

Error ExposedPort::fromJson(const core::json::Object &json, ExposedPort* pOut)
{
   Error error = json::readObject(json,
                                  "targetPort", &pOut->targetPort,
                                  "publishedPort", &pOut->publishedPort);
   if (error)
      return error;

   return Success();
}

core::json::Object ExposedPort::toJson() const
{
   json::Object object;
   object["targetPort"] = targetPort;
   object["publishedPort"] = publishedPort;
   return object;
}

Error Mount::fromJson(const json::Object &json, Mount *pOut)
{
   Error error = json::readObject(json,
                                  "source", &pOut->source,
                                  "target", &pOut->target);

   if (error)
      return error;

   error = json::getOptionalParam(json, "readOnly", false, &pOut->readOnly);
   if (error)
      return error;

   return Success();
}

core::json::Object Mount::toJson() const
{
   json::Object object;
   object["source"] = source;
   object["target"] = target;
   object["readOnly"] = readOnly;
   return object;
}

Error JobConfig::fromJson(const json::Object &json, JobConfig *pOut)
{
   Error error = json::readObject(json,
                                  "name", &pOut->name,
                                  "valueType", &pOut->valueType,
                                  "value", &pOut->value);
   if (error)
      return error;

   return Success();
}

core::json::Object JobConfig::toJson() const
{
   json::Object object;
   object["name"] = name;
   object["valueType"] = valueType;
   return object;
}

Error ResourceLimit::fromJson(const json::Object &json, ResourceLimit *pOut)
{
   Error error = json::readObject(json,
                                  "type", &pOut->type,
                                  "value", &pOut->value);
   if (error)
      return error;

   return Success();
}

core::json::Object ResourceLimit::toJson() const
{
   json::Object object;
   object["type"] = type;
   object["value"] = value;
   return object;
}

Error Job::fromJson(const json::Object &jobJson, JobPtr *pOut)
{
   pOut->reset(new Job());
   Job* const job = pOut->get();

   Error error = json::readObject(jobJson,
                                  "name", &job->name,
                                  "user", &job->user);
   if (error)
      return error;

   // read optional params
   error = json::getOptionalParam(jobJson, "id", std::string(), &job->id);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "exitCode", -1, &job->exitCode);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "status", std::string(), &job->status);
   if (error)
      return error;

   pid_t pid;
   error = json::getOptionalParam(jobJson, "pid", -1, &pid);
   if (error)
      return error;

   if (pid >= 0)
      job->pid = pid;

   error = json::getOptionalParam(jobJson, "command", std::string(), &job->command);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "exe", std::string(), &job->exe);
   if (error)
      return error;

   if (job->command.empty() && job->exe.empty())
      return Error(json::errc::ParamMissing, ERROR_LOCATION);

   error = json::getOptionalParam(jobJson, "stdoutFile", std::string(), &job->stdoutFile);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "stderrFile", std::string(), &job->stderrFile);
   if (error)
      return error;

   std::string lastUpdateTimeIsoStr;
   error = json::getOptionalParam(jobJson, "lastUpdateTime", std::string(), &lastUpdateTimeIsoStr);
   if (error)
      return error;

   if (!lastUpdateTimeIsoStr.empty())
   {
      if (!date_time::parseUtcTimeFromFormatString(lastUpdateTimeIsoStr,
                                                   "%Y-%m-%dT%H:%M:%S%F",
                                                   &job->lastUpdateTime))
      {
         return Error(json::errc::ParseError, ERROR_LOCATION);
      }
   }

   std::string submissionTimeIsoStr;
   error = json::getOptionalParam(jobJson, "submissionTime", std::string(), &submissionTimeIsoStr);
   if (error)
      return error;

   if (!submissionTimeIsoStr.empty())
   {
      if (!date_time::parseUtcTimeFromFormatString(submissionTimeIsoStr,
                                                   "%Y-%m-%dT%H:%M:%S%F",
                                                   &job->submissionTime))
      {
         return Error(json::errc::ParseError, ERROR_LOCATION);
      }
   }

   error = json::getOptionalParam(jobJson, "stdin", std::string(), &job->stdin);
   if (error)
      return error;

   json::Array argsJson;
   error = json::getOptionalParam(jobJson, "args", json::Array(), &argsJson);
   if (error)
      return error;

   if (!json::fillVectorString(argsJson, &job->args))
      return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

   json::Array environmentJson;
   error = json::getOptionalParam(jobJson, "environment", json::Array(), &environmentJson);
   if (error)
      return error;

   for (const json::Value& val : environmentJson)
   {
      const json::Object& obj = val.get_obj();

      std::string name;
      std::string value;

      error = json::readObject(obj, "name", &name, "value", &value);
      if (error)
         return error;

      job->environment.emplace_back(name, value);
   }

   error = json::getOptionalParam(jobJson, "workingDirectory", std::string(), &job->workingDirectory);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "containerImage", std::string(), &job->containerImage);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "host", std::string(), &job->host);
   if (error)
      return error;

   json::Array queuesJson;
   error = json::getOptionalParam(jobJson, "queues", json::Array(), &queuesJson);
   if (error)
      return error;

   for (const json::Value& value : queuesJson)
   {
      if (value.type() != json::StringType)
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      job->queues.push_back(value.get_str());
   }

   json::Array exposedPortsJson;
   error = json::getOptionalParam(jobJson, "exposedPorts", json::Array(), &exposedPortsJson);
   if (error)
      return error;

   for (const json::Value& value : exposedPortsJson)
   {
      if (value.type() != json::ObjectType)
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      ExposedPort port;
      error = ExposedPort::fromJson(value.get_obj(), &port);
      if (error)
         return error;

      job->exposedPorts.push_back(port);
   }

   json::Array mountsJson;
   error = json::getOptionalParam(jobJson, "mounts", json::Array(), &mountsJson);
   if (error)
      return error;

   for (const json::Value& value : mountsJson)
   {
      if (value.type() != json::ObjectType)
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      Mount mount;
      error = Mount::fromJson(value.get_obj(), &mount);
      if (error)
         return error;

      job->mounts.push_back(mount);
   }

   json::Array configJson;
   error = json::getOptionalParam(jobJson, "config", json::Array(), &configJson);
   if (error)
      return error;

   for (const json::Value& value : configJson)
   {
      if (value.type() != json::ObjectType)
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      JobConfig config;
      error = JobConfig::fromJson(value.get_obj(), &config);
      if (error)
         return error;

      job->config.push_back(config);
   }

   json::Array resourceLimitsJson;
   error = json::getOptionalParam(jobJson, "resourceLimits", json::Array(), &resourceLimitsJson);
   if (error)
      return error;

   for (const json::Value& value : resourceLimitsJson)
   {
      if (value.type() != json::ObjectType)
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      ResourceLimit limit;
      error = ResourceLimit::fromJson(value.get_obj(), &limit);
      if (error)
         return error;

      job->resourceLimits.push_back(limit);
   }

   json::Array tagsJson;
   error = json::getOptionalParam(jobJson, "tags", json::Array(), &tagsJson);
   if (error)
      return error;

   for (const json::Value& value : tagsJson)
   {
      if (value.type() != json::StringType)
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      job->tags.push_back(value.get_str());
   }

   return Success();
}

core::json::Object Job::toJson() const
{
   json::Object object;
   object["id"] = id;
   if (!cluster.empty())
      object["cluster"] = cluster;
   object["name"] = name;
   object["user"] = user;
   object["queues"] = json::toJsonArray(queues);
   object["workingDirectory"] = workingDirectory;
   object["containerImage"] = containerImage;
   object["host"] = host;
   object["status"] = status;

   if (pid != boost::none)
      object["pid"] = pid.get();

   object["exitCode"] = exitCode;
   object["command"] = command;
   object["exe"] = exe;
   object["stdoutFile"] = stdoutFile;
   object["stderrFile"] = stderrFile;
   object["stdin"] = stdin;
   object["args"] = json::toJsonArray(args);

   json::Array environmentArray;
   for (const std::pair<std::string, std::string>& env : environment)
   {
      json::Object envObj;
      envObj["name"] = env.first;
      envObj["value"] = env.second;
      environmentArray.push_back(envObj);
   }
   object["environment"] = environmentArray;

   if (lastUpdateTime != boost::posix_time::not_a_date_time)
      object["lastUpdateTime"] = date_time::format(lastUpdateTime, "%Y-%m-%dT%H:%M:%S%F");

   if (submissionTime != boost::posix_time::not_a_date_time)
      object["submissionTime"] = date_time::format(submissionTime, "%Y-%m-%dT%H:%M:%S%F");

   json::Array portsArray;
   std::for_each(exposedPorts.begin(), exposedPorts.end(), [&](const ExposedPort& port)
   {
      portsArray.push_back(port.toJson());
   });
   object["exposedPorts"] = portsArray;

   json::Array mountsArray;
   std::for_each(mounts.begin(), mounts.end(), [&](const Mount& mount)
   {
      mountsArray.push_back(mount.toJson());
   });
   object["mounts"] = mountsArray;

   json::Array configArray;
   std::for_each(config.begin(), config.end(), [&](const JobConfig& config)
   {
      configArray.push_back(config.toJson());
   });
   object["config"] = configArray;

   json::Array limitsArray;
   std::for_each(resourceLimits.begin(), resourceLimits.end(), [&](const ResourceLimit& limit)
   {
      limitsArray.push_back(limit.toJson());
   });
   object["resourceLimits"] = limitsArray;

   json::Array tagsArray;
   std::for_each(tags.begin(), tags.end(), [&](const std::string& tag)
   {
      tagsArray.push_back(tag);
   });
   object["tags"] = tagsArray;

   return object;
}

bool Job::matchesTags(const std::vector<std::string>& expectedTags)
{
   if (expectedTags.size() == 0)
      return true;

   if (expectedTags.size() > tags.size())
      return false; // we cannot possibly have all expected tags if we have less tags

   for (const std::string& expectedTag : expectedTags)
   {
      bool hasTag = false;

      for (const std::string& actualTag : tags)
      {
         if (actualTag == expectedTag)
         {
            hasTag = true;
            break;
         }
      }

      if (!hasTag)
         return false;
   }

   return true;
}

bool Job::getJobConfig(const std::string& configOption, std::string* pValue)
{
   for (const JobConfig& param : config)
   {
      if (param.name == configOption)
      {
         *pValue = param.value;
         return true;
      }
   }

   return false;
}

bool Job::userCanAccess(const std::string& username)
{
   return (username == "*" || username == user);
}

boost::unique_lock<boost::mutex>
Job::lock()
{
   return boost::unique_lock<boost::mutex>(mutex_);
}

constexpr const char* Job::Status::Pending;
constexpr const char* Job::Status::Running;
constexpr const char* Job::Status::Suspended;
constexpr const char* Job::Status::Failed;
constexpr const char* Job::Status::Finished;
constexpr const char* Job::Status::Killed;

} // namespace impls
} // namespace spawner
} // namespace rstudio
