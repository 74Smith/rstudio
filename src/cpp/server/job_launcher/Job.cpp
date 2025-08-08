/*
 * Job.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include "Job.hpp"

#include <boost/algorithm/string.hpp>

#include <core/DateTime.hpp>
#include <core/r_util/RSessionContext.hpp>

#include <server_core/launcher/LauncherConstants.hpp>


namespace rstudio {
namespace job_launcher {
namespace impls {

using namespace core;

namespace {

class CommonMountSourceVisitor : public boost::static_visitor<>
{
public:
   CommonMountSourceVisitor(std::string* pType, json::Object* pSource) : pType(pType), pSource(pSource) {}

   void operator()(const HostMount& mount) const
   {
      *pType = "host";
      *pSource = mount.toJson();
   }

   void operator()(const NfsMount& mount) const
   {
      *pType = "nfs";
      *pSource = mount.toJson();
   }

   void operator()(const CephFsMount& mount) const
   {
      *pType = "cephFs";
      *pSource = mount.toJson();
   }

   void operator()(const GlusterFsMount& mount) const
   {
      *pType = "glusterFs";
      *pSource = mount.toJson();
   }

   void operator()(const AzureFileMount& mount) const
   {
      *pType = "azureFile";
      *pSource = mount.toJson();
   }

   void operator()(const PassthroughMount& mount) const
   {
      *pType = "passthrough";
      *pSource = mount.toJson();
   }

private:
   std::string* pType;
   json::Object* pSource;
};

bool isSecureConfigName(const std::string name)
{
   // Don't display these values in debug output
   return name == "encryptedPassword" || name == "initializationVector";
}

bool isSecureEnvVar(const std::string& varName)
{
   // Don't display RSTUDIO_SIGNING_KEY, RS_SESSION_SSL_CERT and RS_SESSION_SSL_CERT_KEY in debug logs
   return varName.find("_KEY") != std::string::npos || varName.find("_CERT") != std::string::npos || varName.find("_COOKIE") != std::string::npos;
}

} // anonymous namespace

Error parseError(const std::string& objectName, const json::Object& object, const core::Error& error)
{
   Error err = error;

   if (error)
   {
      std::string description = err.getProperty("description");
      description += " on object " + objectName + ": " + object.write();
      err.addOrUpdateProperty("description", description);
   }

   return err;
}

Error ExposedPort::fromJson(const json::Object& json, ExposedPort* pOut)
{
   Error error = json::readObject(json, "targetPort", pOut->targetPort);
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

MountSource::MountSource() : type("Unknown") {}

MountSource::MountSource(const std::string& type, const json::Object& source) : type(type), source(source)
{
   Error constructError;

   // construction via type and object
   // if this is a known type, attempt to provide the mount object
   if (type == "host")
   {
      HostMount hostMount;
      constructError = HostMount::fromJson(source, &hostMount);
      if (!constructError)
         mount = hostMount;
   }
   else if (type == "nfs")
   {
      NfsMount nfsMount;
      constructError = NfsMount::fromJson(source, &nfsMount);
      if (!constructError)
         mount = nfsMount;
   }
   else if (type == "cephFs")
   {
      CephFsMount cephFsMount;
      constructError = CephFsMount::fromJson(source, &cephFsMount);
      if (!constructError)
         mount = cephFsMount;
   }
   else if (type == "glusterFs")
   {
      GlusterFsMount glusterFsMount;
      constructError = GlusterFsMount::fromJson(source, &glusterFsMount);
      if (!constructError)
         mount = glusterFsMount;
   }
   else if (type == "azureFile")
   {
      AzureFileMount azureFileMount;
      constructError = AzureFileMount::fromJson(source, &azureFileMount);
      if (!constructError)
         mount = azureFileMount;
   }
   else if (type == "passthrough")
   {
      PassthroughMount passthroughMount(source);
      mount = passthroughMount;
   }

   if (constructError)
      error = constructError;
}

MountSource::MountSource(const CommonMountSource& mountSource)
{
   // construction via one of the common (shared) mount types
   CommonMountSourceVisitor visitor(&type, &source);
   boost::apply_visitor(visitor, mountSource);
   mount = mountSource;
}

Error MountSource::fromJson(const json::Object& json, MountSource* pOut)
{
   std::string type;
   json::Object source;

   Error error = json::readObject(json, "type", type, "source", source);
   if (error)
      return parseError("mountSource", json, error);

   *pOut = MountSource(type, source);
   if (pOut->error)
      return pOut->error.get();

   return Success();
}

json::Object MountSource::toJson() const
{
   json::Object mountSource;
   mountSource["type"] = type;
   mountSource["source"] = source;
   return mountSource;
}

Error Mount::fromJson(const json::Object& json, Mount* pOut)
{
   json::Object mountSourceObj;
   Error error = json::readObject(json, "mountPath", pOut->mountPath, "mountSource", mountSourceObj);

   if (error)
      return parseError("mount", json, error);

   error = json::getOptionalParam(json, "name", std::string(), &pOut->name);

   error = MountSource::fromJson(mountSourceObj, &pOut->mountSource);
   if (error)
      return parseError("mount", json, error);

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
   object["mountSource"] = mountSource.toJson();
   if (!name.empty())
      object["name"] = name;
   return object;
}

Error HostMount::fromJson(const json::Object& json, HostMount* pOut)
{
   Error error = json::readObject(json, "path", pOut->path);
   return parseError("hostMount", json, error);
}

json::Object HostMount::toJson() const
{
   json::Object object;
   object["path"] = path;
   return object;
}

Error NfsMount::fromJson(const json::Object& json, NfsMount* pOut)
{
   Error error = json::readObject(json, "host", pOut->host, "path", pOut->path);
   return parseError("nfsMount", json, error);
}

json::Object NfsMount::toJson() const
{
   json::Object object;
   object["host"] = host;
   object["path"] = path;
   return object;
}

Error CephFsMount::fromJson(const json::Object& json, CephFsMount* pOut)
{
   Error error = json::readObject(json, "monitors", pOut->monitors);
   if (error)
      return parseError("cephFsMount", json, error);

   error = json::getOptionalParam(json, "path", std::string(), &pOut->path);
   if (error)
      return parseError("cephFsMount", json, error);

   error = json::getOptionalParam(json, "user", std::string(), &pOut->user);
   if (error)
      return parseError("cephFsMount", json, error);

   error = json::getOptionalParam(json, "secretFile", std::string(), &pOut->secretFile);
   if (error)
      return parseError("cephFsMount", json, error);

   error = json::getOptionalParam(json, "secretRef", std::string(), &pOut->secretRef);
   return parseError("cephFsMount", json, error);
}

json::Object CephFsMount::toJson() const
{
   json::Object object;
   object["monitors"] = json::toJsonArray(monitors);
   if (!path.empty())
      object["path"] = path;
   if (!user.empty())
      object["user"] = user;
   if (!secretFile.empty())
      object["secretFile"] = secretFile;
   if (!secretRef.empty())
      object["secretRef"] = secretRef;
   return object;
}

Error GlusterFsMount::fromJson(const json::Object& json, GlusterFsMount* pOut)
{
   Error error = json::readObject(json, "endpoints", pOut->endpoints, "path", pOut->path);
   return parseError("glusterFsMount", json, error);
}

json::Object GlusterFsMount::toJson() const
{
   json::Object object;
   object["endpoints"] = endpoints;
   object["path"] = path;
   return object;
}

Error AzureFileMount::fromJson(const json::Object& json, AzureFileMount* pOut)
{
   Error error = json::readObject(json, "secretName", pOut->secretName, "shareName", pOut->shareName);
   return parseError("azureFileMount", json, error);
}

json::Object AzureFileMount::toJson() const
{
   json::Object object;
   object["secretName"] = secretName;
   object["shareName"] = shareName;
   return object;
}

Error JobConfig::fromJson(const json::Object& json, JobConfig* pOut)
{
   Error error = json::readObject(json, "name", pOut->name, "value", pOut->value);
   if (error)
      return parseError("jobConfig", json, error);

   error = json::getOptionalParam(json, "valueType", std::string(), &pOut->valueType);
   return parseError("jobConfig", json, error);
}

json::Object JobConfig::toJson(const bool debug) const
{
   json::Object object;
   object["name"] = name;
   if (!valueType.empty())
      object["valueType"] = valueType;
   if (!value.empty())
   {
      std::string useValue = value;
      if (debug && isSecureConfigName(name))
         useValue = "...secure config value omitted...";
      object["value"] = useValue;
   }
   return object;
}

Error ResourceLimit::fromJson(const json::Object& json, ResourceLimit* pOut)
{
   Error error = json::readObject(json, "type", pOut->type, "value", pOut->value);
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
   Error error = json::readObject(json, "image", pOut->image);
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

   json::Array supplementalGroups;
   error = json::getOptionalParam(json, "supplementalGroupIds", json::Array(), &supplementalGroups);
   if (error)
      return parseError("container", json, error);

   if (runAsUserId != 0)
      pOut->runAsUserId = runAsUserId;

   if (runAsGroupId != 0)
      pOut->runAsGroupId = runAsGroupId;

   if (!supplementalGroups.isEmpty())
   {
      bool success = supplementalGroups.toVectorInt(pOut->supplementalGroupIds);
      if (!success)
      {
         Error paramError = Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);
         paramError.addProperty("description", "Invalid supplementalGroupIds array");
         return parseError("container", json, paramError);
      }
   }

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
   if (!supplementalGroupIds.empty())
      container["supplementalGroupIds"] = json::toJsonArray(supplementalGroupIds);
   return container;
}

Error InitContainer::fromJson(const json::Object& json, InitContainer* pOut)
{
   Error error = json::readObject(json, "image", pOut->image);
   if (error)
      return parseError("initContainer", json, error);

   error = json::readObject(json, "name", pOut->name);
   if (error)
      return parseError("initContainer", json, error);

   error = json::getOptionalParam(json, "command", std::string(), &pOut->command);
   if (error)
      return parseError("initContainer", json, error);

   error = json::getOptionalParam(json, "exe", std::string(), &pOut->exe);
   if (error)
      return parseError("initContainer", json, error);

  json::Array argsJson;
    error = json::getOptionalParam(json, "args", json::Array(), &argsJson);
    if (error)
        return error;

    if (!argsJson.toVectorString(pOut->args))
        return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

   json::Array environmentJson;
   error = json::getOptionalParam(json, "environment", json::Array(), &environmentJson);
   if (error)
      return error;

   for (const json::Value& val : environmentJson)
   {
      const json::Object& obj = val.getObject();

      std::string name;
      std::string value;

      error = json::readObject(obj, "name", name, "value", value);
      if (error)
         return error;

      pOut->environment.emplace_back(name, value);
   }

   json::Array mountsJson;
   error = json::getOptionalParam(json, "mounts", json::Array(), &mountsJson);
   if (error)
      return parseError("initContainer", json, error);

   for (const json::Value& value : mountsJson)
   {
      if (!value.isObject())
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

      Mount mount;
      error = Mount::fromJson(value.getObject(), &mount);
      if (error)
         return error;

      pOut->mounts.push_back(mount);
   }

   return Success();
}

json::Object InitContainer::toJson() const
{
    json::Object object;
    object["image"] = image;
    object["name"] = name;
    if (!command.empty())
        object["command"] = command;
    if (!exe.empty())
        object["exe"] = exe;

    if (!environment.empty())
    {
        json::Array environmentArray;
        for (const std::pair<std::string, std::string>& env : environment)
        {
            json::Object envObj;
            envObj["name"] = env.first;
            envObj["value"] = env.second;
            environmentArray.push_back(envObj);
        }
        object["environment"] = environmentArray;
    }

    if (!args.empty())
        object["args"] = json::toJsonArray(args);

    json::Array mountsArray;
    std::for_each(mounts.begin(), mounts.end(), [&](const Mount& mount) { mountsArray.push_back(mount.toJson()); });
    object["mounts"] = mountsArray;

    return object;
}

Error PlacementConstraint::fromJson(const json::Object& json, PlacementConstraint* pConstraint)
{
   Error error = json::readObject(json, "name", pConstraint->name);
   if (error)
      return parseError("placementConstraint", json, error);

   error = json::getOptionalParam(json, "value", std::string(), &pConstraint->value);
   if (error)
      return parseError("placementConstraint", json, error);

   return Success();
}

Error PlacementConstraint::arrayFromStr(const std::string& placementStr, std::vector<PlacementConstraint>* pConstraints)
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
            return systemError(
               boost::system::errc::invalid_argument, "Constraint " + constraint + " missing value", ERROR_LOCATION);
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

Error Job::fromJson(const json::Object& jobJson, JobPtr* pOut, bool validate)
{
   pOut->reset(new Job());
   Job* const job = pOut->get();

   if (validate)
   {
      // when validating a job object, the job name is required
      Error error = json::readObject(jobJson, "name", job->name);
      if (error)
         return error;
   }
   else
   {
      Error error = json::getOptionalParam(jobJson, "name", std::string(), &job->name);
      if (error)
         return error;
   }

   // read optional params
   Error error = json::getOptionalParam(jobJson, "user", std::string(), &job->user);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "group", std::string(), &job->group);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "id", std::string(), &job->id);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "cluster", std::string(), &job->cluster);
   if (error)
      return error;

   if (jobJson.hasMember("exitCode"))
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

   error = json::getOptionalParam(jobJson, "statusMessage", std::string(), &job->statusMessage);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "statusCode", std::string(), &job->statusCode);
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

   if (!container.isEmpty())
   {
      Container c;
      error = Container::fromJson(container, &c);
      if (error)
         return error;

      job->container = c;
   }

   json::Array initContainers;
   error = json::getOptionalParam(jobJson, "initContainers", json::Array(), &initContainers);
   if (error)
      return error;

   for (const json::Value& value : initContainers)
   {
      if (!value.isObject())
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

      InitContainer initContainer;
      error = InitContainer::fromJson(value.getObject(), &initContainer);
      if (error)
         return error;

      job->initContainers.push_back(initContainer);
   }

   if (job->command.empty() && job->exe.empty() && (!job->container || job->container.get().image.empty()) && validate)
   {
      Error paramError = Error(core::json::errc::ParamMissing, ERROR_LOCATION);
      paramError.addProperty("description", "Must specify one of command, exe, or container.image");
      return paramError;
   }

   if (!job->command.empty() && !job->exe.empty())
   {
      Error paramError = Error(core::json::errc::ParamInvalid, ERROR_LOCATION);
      paramError.addProperty("description", "Cannot specify both command and exe");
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
      if (!date_time::parseUtcTimeFromIso8601String(lastUpdateTimeIsoStr, &job->lastUpdateTime))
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
      if (!date_time::parseUtcTimeFromIso8601String(submissionTimeIsoStr, &job->submissionTime))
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

   if (!argsJson.toVectorString(job->args))
      return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

   json::Array environmentJson;
   error = json::getOptionalParam(jobJson, "environment", json::Array(), &environmentJson);
   if (error)
      return error;

   for (const json::Value& val : environmentJson)
   {
      const json::Object& obj = val.getObject();

      std::string name;
      std::string value;

      error = json::readObject(obj, "name", name, "value", value);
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
      const json::Object& obj = val.getObject();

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
      if (!value.isString())
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

      job->queues.push_back(value.getString());
   }

   json::Array exposedPortsJson;
   error = json::getOptionalParam(jobJson, "exposedPorts", json::Array(), &exposedPortsJson);
   if (error)
      return error;

   for (const json::Value& value : exposedPortsJson)
   {
      if (!value.isObject())
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

      ExposedPort port;
      error = ExposedPort::fromJson(value.getObject(), &port);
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
      if (!value.isObject())
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

      Mount mount;
      error = Mount::fromJson(value.getObject(), &mount);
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
      if (!value.isObject())
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

      JobConfig config;
      error = JobConfig::fromJson(value.getObject(), &config);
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
      if (!value.isObject())
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

      ResourceLimit limit;
      error = ResourceLimit::fromJson(value.getObject(), &limit);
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
      if (!value.isString())
         return Error(core::json::errc::ParamTypeMismatch, ERROR_LOCATION);

      job->tags.push_back(value.getString());
   }

   error = json::getOptionalParam(jobJson, "metadata", json::Object(), &job->metadata);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "resourceProfile", std::string(), &job->resourceProfile);
   if (error)
      return error;

   error = json::getOptionalParam(jobJson, "instanceId", std::string(), &job->instanceId);
   if (error)
      return error;

   return Success();
}

json::Object Job::toJson(bool debug) const
{
   json::Object object;
   object["id"] = id;
   if (!cluster.empty())
      object["cluster"] = cluster;
   object["name"] = name;
   if (!group.empty())
      object["group"] = group;
   object["user"] = user;
   object["queues"] = json::toJsonArray(queues);
   object["workingDirectory"] = workingDirectory;

   if (container != boost::none)
      object["container"] = container.get().toJson();

   if (!initContainers.empty())
   {
      json::Array initContainersArray;
      for (const InitContainer& initContainer : initContainers)
      {
         initContainersArray.push_back(initContainer.toJson());
      }
      object["initContainers"] = initContainersArray;
   }

   object["host"] = host;
   object["status"] = status;

   if (!statusMessage.empty())
      object["statusMessage"] = statusMessage;
   if (!statusCode.empty())
      object["statusCode"] = statusCode;

   if (pid != boost::none)
      object["pid"] = pid.get();

   if (exitCode != boost::none)
      object["exitCode"] = exitCode.get();

   object["command"] = command;
   object["exe"] = exe;
   object["stdoutFile"] = stdoutFile;
   object["stderrFile"] = stderrFile;
   object["stdin"] = debug ? "stdin size: " + std::to_string(stdin.size()) : stdin;
   object["args"] = json::toJsonArray(args);

   json::Array environmentArray;
   for (const std::pair<std::string, std::string>& env : environment)
   {
      json::Object envObj;
      std::string val = env.second;
      if (debug && isSecureEnvVar(env.first))
         val = "...security key omitted...";
      envObj["name"] = env.first;
      envObj["value"] = val;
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
      object["lastUpdateTime"] = date_time::format(lastUpdateTime, date_time::kIso8601Format);

   if (submissionTime != boost::posix_time::not_a_date_time)
      object["submissionTime"] = date_time::format(submissionTime, date_time::kIso8601Format);

   json::Array portsArray;
   std::for_each(
      exposedPorts.begin(), exposedPorts.end(), [&](const ExposedPort& port) { portsArray.push_back(port.toJson()); });
   object["exposedPorts"] = portsArray;

   json::Array mountsArray;
   std::for_each(mounts.begin(), mounts.end(), [&](const Mount& mount) { mountsArray.push_back(mount.toJson()); });
   object["mounts"] = mountsArray;

   json::Array configArray;
   std::for_each(
      config.begin(), config.end(), [&](const JobConfig& config) { configArray.push_back(config.toJson(debug)); });
   object["config"] = configArray;

   json::Array limitsArray;
   std::for_each(resourceLimits.begin(),
                 resourceLimits.end(),
                 [&](const ResourceLimit& limit) { limitsArray.push_back(limit.toJson()); });
   object["resourceLimits"] = limitsArray;

   json::Array tagsArray;
   std::for_each(tags.begin(), tags.end(), [&](const std::string& tag) { tagsArray.push_back(json::Value(tag)); });
   object["tags"] = tagsArray;

   object["metadata"] = metadata;

   object["resourceProfile"] = resourceProfile;

   object["instanceId"] = instanceId;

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

bool Job::hasTag(const std::string& expectedTag) const
{
   std::vector<std::string>::const_iterator iter = std::find_if(tags.begin(), tags.end(),
        [expectedTag](const std::string& toMatch)
        {
           return expectedTag == toMatch;
        });
   return iter != tags.end();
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

boost::optional<std::string> Job::getEditor() const
{
   // Currently the same tag string is used to identify a job as a session and a session as using the rstudio editor
   // To work around this for now, we default to the RStudio editor and explicitly check for every other editor.
   // See #8516
   boost::optional<std::string> editor;
   if(!hasTag(kLauncherRSessionTag))
   {
      // Not a session
      return editor;
   }

   editor = kWorkbenchRStudio;
   if (hasTag(kLauncherJupyterSessionTag))
   {
      editor = kWorkbenchJupyterLab;
   }
   else if (hasTag(kLauncherVSCodeSessionTag))
   {
      editor = kWorkbenchVSCode;
   }
   else if (hasTag(kLauncherPositronSessionTag))
   {
      editor = kWorkbenchPositron;
   }

   return editor;
}

boost::unique_lock<boost::mutex> Job::lock()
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
