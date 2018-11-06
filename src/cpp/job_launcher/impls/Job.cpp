/*
 * Job.cpp
 *
 * Copyright (C) 2017-18-18 by RStudio, Inc.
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

#include <boost/algorithm/string.hpp>

#include <core/DateTime.hpp>

#include <impls/Job.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

using namespace core;
namespace json = rapid_json;

#define kSessionIdTag "rstudio-r-session-id"

namespace {

class MountSerializerVisitor : public boost::static_visitor<>
{
public:
   MountSerializerVisitor(json::Object& obj) : obj_(obj) {}

   void operator()(const HostMount& mount) const
   {
      obj_["hostMount"] = mount.toJson();
   }

   void operator()(const NfsMount& mount) const
   {
      obj_["nfsMount"] = mount.toJson();
   }

private:
   json::Object& obj_;
};

} // anonymous namespace

Error parseError(const std::string& objectName,
                 const json::Object& object,
                 const core::Error& error)
{
   Error err = error;

   if (error)
   {
      std::string description = err.getProperty("description");
      description += " on object " + objectName + ": " + json::write(object);
      err.addOrUpdateProperty("description", description);
   }

   return err;
}

Error ExposedPort::fromJson(const json::Object &json, ExposedPort* pOut)
{
   Error error = json::readObject(json,
                                  "targetPort", &pOut->targetPort);
   if (error)
      return parseError("exposedPort", json, error);

   error = json::getOptionalParam(json, "protocol", std::string("TCP"), &pOut->protocol);
   if (error)
      return parseError("exposedPort", json, error);

   int publishedPort;
   error = json::getOptionalParam(json, "publishedPort", 0, &publishedPort);

   if (publishedPort != 0)
      pOut->publishedPort = publishedPort;

   return parseError("exposedPort", json, error);
}

json::Object ExposedPort::toJson() const
{
   json::Object object;
   object["targetPort"] = targetPort;

   if (publishedPort)
      object["publishedPort"] = publishedPort.get();

   object["protocol"] = protocol;
   return object;
}

Error Mount::fromJson(const json::Object &json, Mount *pOut)
{
   Error error = json::readObject(json,
                                  "mountPath", &pOut->mountPath);

   if (error)
      return error;

   json::Object hostMountObj;
   error = json::getOptionalParam(json, "hostMount", json::Object(), &hostMountObj);
   if (error)
      return parseError("mount", json, error);

   json::Object nfsMountObj;
   error = json::getOptionalParam(json, "nfsMount", json::Object(), &nfsMountObj);
   if (error)
      return parseError("mount", json, error);

   if (!hostMountObj.empty())
   {
      HostMount hostMount;
      error = HostMount::fromJson(hostMountObj, &hostMount);
      if (error)
         return error;

      pOut->mount = hostMount;
   }
   else if (!nfsMountObj.empty())
   {
      NfsMount nfsMount;
      error = NfsMount::fromJson(nfsMountObj, &nfsMount);
      if (error)
         return error;

      pOut->mount = nfsMount;
   }
   else
   {
      Error paramError = Error(core::json::errc::ParamMissing, ERROR_LOCATION);
      paramError.addProperty("description",
                             "One of hostMount or nfsMount required");
      return parseError("mount", json, paramError);
   }

   error = json::getOptionalParam(json, "readOnly", false, &pOut->readOnly);
   if (error)
      return parseError("mount", json, error);

   return Success();
}

json::Object Mount::toJson() const
{
   json::Object object;
   object["mountPath"] = mountPath;
   object["readOnly"] = readOnly;

   boost::apply_visitor(MountSerializerVisitor(object), mount);

   return object;
}

Error HostMount::fromJson(const json::Object &json, HostMount *pOut)
{
   Error error = json::readObject(json,
                                  "path", &pOut->path);
   return parseError("hostMount", json, error);
}

json::Object HostMount::toJson() const
{
   json::Object object;
   object["path"] = path;
   return object;
}

Error NfsMount::fromJson(const json::Object &json, NfsMount *pOut)
{
   Error error = json::readObject(json,
                                  "host", &pOut->host,
                                  "path", &pOut->path);
   return parseError("nfsMount", json, error);
}

json::Object NfsMount::toJson() const
{
   json::Object object;
   object["host"] = host;
   object["path"] = path;
   return object;
}

Error JobConfig::fromJson(const json::Object &json, JobConfig *pOut)
{
   Error error = json::readObject(json,
                                  "name", &pOut->name,
                                  "valueType", &pOut->valueType,
                                  "value", &pOut->value);
   return parseError("jobConfig", json, error);
}

json::Object JobConfig::toJson() const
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
   return parseError("resourceLimit", json, error);
}

json::Object ResourceLimit::toJson() const
{
   json::Object object;
   object["type"] = type;
   if (!value.empty())
      object["value"] = value;
   if (!defaultValue.empty())
      object["defaultValue"] = defaultValue;
   if (!maxValue.empty())
      object["maxValue"] = maxValue;

   return object;
}

Error Container::fromJson(const json::Object& json, Container* pOut)
{
   Error error = json::readObject(json, "image", &pOut->image);
   if (error)
      return parseError("container", json, error);

   int runAsUserId;
   error = json::getOptionalParam(json, "runAsUserId", 0, &runAsUserId);
   if (error)
      return parseError("container", json, error);

   int runAsGroupId;
   error = json::getOptionalParam(json, "runAsGroupId", 0, &runAsGroupId);
   if (error)
      return parseError("container", json, error);

   if (runAsUserId != 0)
      pOut->runAsUserId = runAsUserId;

   if (runAsGroupId != 0)
      pOut->runAsGroupId = runAsGroupId;

   return Success();
}

json::Object Container::toJson() const
{
   json::Object container;
   container["image"] = image;
   if (runAsUserId)
      container["runAsUserId"] = runAsUserId.get();
   if (runAsGroupId)
      container["runAsGroupId"] = runAsGroupId.get();
   return container;
}

Error PlacementConstraint::fromJson(const json::Object& json,
                                    PlacementConstraint* pConstraint)
{
   Error error = json::readObject(json, "name", &pConstraint->name);
   if (error)
      return parseError("placementConstraint", json, error);

   error = json::getOptionalParam(json, "value", std::string(), &pConstraint->value);
   if (error)
      return parseError("placementConstraint", json, error);

   return Success();
}

Error PlacementConstraint::arrayFromStr(const std::string& placementStr,
                                        std::vector<PlacementConstraint>* pConstraints)
{
   if (placementStr.empty())
      return Success();

   std::vector<std::string> constraints;
   boost::algorithm::split(constraints, placementStr, boost::algorithm::is_any_of(","));

   for (const std::string& constraint : constraints)
   {
      size_t index = constraint.find(':');
      if (index == std::string::npos)
      {
         // no : in the constraint, meaning it's just a name
         pConstraints->emplace_back(constraint);
      }
      else
      {
         if (index == constraint.size() - 1)
         {
            return systemError(boost::system::errc::invalid_argument,
                               "Constraint " + constraint + " missing value",
                               ERROR_LOCATION);
         }

         pConstraints->emplace_back(constraint.substr(0, index), constraint.substr(index + 1));
      }
   }

   return Success();
}

json::Object PlacementConstraint::toJson() const
{
   json::Object constraint;
   constraint["name"] = name;
   if (!value.empty())
      constraint["value"] = value;
   return constraint;
}

Error Job::fromJson(const json::Object &jobJson,
                    JobPtr *pOut,
                    bool validate)
{
   pOut->reset(new Job());
   Job* const job = pOut->get();

   if (validate)
   {
      // when validating a job object, the name and user are required
      // this is used when parsing a job on submit
      Error error = json::readObject(jobJson,
                                     "name", &job->name,
                                     "user", &job->user);
      if (error)
         return error;
   }
   else
   {
      Error error = json::getOptionalParam(jobJson, "name", std::string(), &job->name);
      if (error)
         return error;

      error = json::getOptionalParam(jobJson, "user", std::string(), &job->user);
      if (error)
         return error;
   }

   // read optional params
   Error error = json::getOptionalParam(jobJson, "id", std::string(), &job->id);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "cluster", std::string(), &job->cluster);
   if (error)
      return error;

   if (jobJson.contains("exitCode"))
   {
      int exitCode;
      error = json::getOptionalParam(jobJson, "exitCode", -1, &exitCode);
      if (error)
         return error;

      job->exitCode = exitCode;
   }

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

   json::Object container;
   error = json::getOptionalParam(jobJson, "container", json::Object(), &container);
   if (error)
      return error;

   if (!container.empty())
   {
      Container c;
      error = Container::fromJson(container, &c);
      if (error)
         return error;

      job->container = c;
   }

   if (job->command.empty() && job->exe.empty() &&
       (!job->container || job->container.get().image.empty()) &&
       validate)
   {
      Error paramError = Error(core::json::errc::ParamMissing, ERROR_LOCATION);
      paramError.addProperty("description",
                             "Must specify one of command, exe, or container.image");
      return paramError;
   }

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
                                                   "%Y-%m-%dT%H:%M:%S%FZ",
                                                   &job->lastUpdateTime))
      {
         return Error(core::json::errc::ParseError, ERROR_LOCATION);
      }
   }

   std::string submissionTimeIsoStr;
   error = json::getOptionalParam(jobJson, "submissionTime", std::string(), &submissionTimeIsoStr);
   if (error)
      return error;

   if (!submissionTimeIsoStr.empty())
   {
      if (!date_time::parseUtcTimeFromFormatString(submissionTimeIsoStr,
                                                   "%Y-%m-%dT%H:%M:%S%FZ",
                                                   &job->submissionTime))
      {
         return Error(core::json::errc::ParseError, ERROR_LOCATION);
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
      return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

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

   json::Array placementConstraintsJson;
   error = json::getOptionalParam(jobJson, "placementConstraints", json::Array(), &placementConstraintsJson);
   if (error)
      return error;

   for (const json::Value& val : placementConstraintsJson)
   {
      const json::Object& obj = val.get_obj();

      PlacementConstraint constraint;
      error = PlacementConstraint::fromJson(obj, &constraint);
      if (error)
         return error;

      job->placementConstraints.push_back(constraint);
   }

   error = json::getOptionalParam(jobJson, "workingDirectory", std::string(), &job->workingDirectory);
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
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

      job->queues.push_back(value.get_str());
   }

   json::Array exposedPortsJson;
   error = json::getOptionalParam(jobJson, "exposedPorts", json::Array(), &exposedPortsJson);
   if (error)
      return error;

   for (const json::Value& value : exposedPortsJson)
   {
      if (value.type() != json::ObjectType)
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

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
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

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
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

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
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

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
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

      job->tags.push_back(value.get_str());
   }

   return Success();
}

json::Object Job::toJson() const
{
   json::Object object;
   object["id"] = id;
   if (!cluster.empty())
      object["cluster"] = cluster;
   object["name"] = name;
   object["user"] = user;
   object["queues"] = json::toJsonArray(queues);
   object["workingDirectory"] = workingDirectory;

   if (container != boost::none)
      object["container"] = container.get().toJson();

   object["host"] = host;
   object["status"] = status;

   if (!statusMessage.empty())
      object["statusMessage"] = statusMessage;

   if (pid != boost::none)
      object["pid"] = pid.get();

   if (exitCode != boost::none)
      object["exitCode"] = exitCode.get();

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

   json::Array placementConstraintsArray;
   for (const PlacementConstraint& constraint : placementConstraints)
   {
      json::Object constraintObj = constraint.toJson();
      placementConstraintsArray.push_back(constraintObj);
   }
   object["placementConstraints"] = placementConstraintsArray;

   if (lastUpdateTime != boost::posix_time::not_a_date_time)
      object["lastUpdateTime"] = date_time::format(lastUpdateTime, "%Y-%m-%dT%H:%M:%S%FZ");

   if (submissionTime != boost::posix_time::not_a_date_time)
      object["submissionTime"] = date_time::format(submissionTime, "%Y-%m-%dT%H:%M:%S%FZ");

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

Error Job::getSessionIdFromJob(std::string* pSessionId) const
{
   // get the session id from the job tags
   std::vector<std::string>::const_iterator iter = std::find_if(tags.begin(), tags.end(),
    [=](const std::string& tag)
    {
      return boost::starts_with(tag, kSessionIdTag);
    });

   if (iter == tags.end())
   {
      return systemError(boost::system::errc::protocol_error,
                         "Could not find session id tag for job",
                         ERROR_LOCATION);
   }

   size_t colonPos = iter->find(':');
   if (colonPos == std::string::npos || colonPos == iter->size() - 1)
   {
      return systemError(boost::system::errc::protocol_error,
                         "Invalid launcher id " + *iter,
                         ERROR_LOCATION);
   }

   *pSessionId = iter->substr(colonPos + 1);
   return Success();
}

boost::unique_lock<boost::mutex>
Job::lock()
{
   return boost::unique_lock<boost::mutex>(mutex_);
}

constexpr const char* ResourceLimit::Type::CpuCount;
constexpr const char* ResourceLimit::Type::CpuTime;
constexpr const char* ResourceLimit::Type::Memory;
constexpr const char* ResourceLimit::Type::MemorySwap;

constexpr const char* Job::Status::Pending;
constexpr const char* Job::Status::Running;
constexpr const char* Job::Status::Suspended;
constexpr const char* Job::Status::Failed;
constexpr const char* Job::Status::Finished;
constexpr const char* Job::Status::Killed;
constexpr const char* Job::Status::Canceled;

} // namespace impls
} // namespace job_launcher
} // namespace rstudio
