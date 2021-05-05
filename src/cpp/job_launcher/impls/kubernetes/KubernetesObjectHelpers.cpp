/*
 * KubernetesObjectHelpers.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#include "KubernetesObjectHelpers.hpp"
#include "Constants.hpp"

#include <boost/algorithm/hex.hpp>
#include <boost/algorithm/string.hpp>
#include <boost/regex.hpp>

#include <core/DateTime.hpp>
#include <core/Log.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/system/Crypto.hpp>

#include <shared_core/SafeConvert.hpp>

#include <launcher/Util.hpp>

#include "UserProfiles.hpp"

#define kMaxJobNameLength 63

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

using namespace rstudio::core;

namespace {

class MountVisitor : public boost::static_visitor<>
{
public:
   MountVisitor(json::Object& volume) : volume_(volume) {}

   void operator()(const HostMount& mount) const
   {
      json::Object hostPath;
      hostPath["type"] = "Directory";
      hostPath["path"] = mount.path;
      volume_["hostPath"] = hostPath;
   }

   void operator()(const NfsMount& mount) const
   {
      json::Object hostPath;
      hostPath["server"] = mount.host;
      hostPath["path"] = mount.path;
      volume_["nfs"] = hostPath;
   }

   void operator()(const CephFsMount& mount) const
   {
      volume_["cephfs"] = mount.toJson();
   }

   void operator()(const GlusterFsMount& mount) const
   {
      volume_["glusterfs"] = mount.toJson();
   }

   void operator()(const AzureFileMount& mount) const
   {
      volume_["azureFile"] = mount.toJson();
   }

   void operator()(const PassthroughMount& mount) const
   {
      json::Object mountObj = mount.toJson();
      volume_ = json::Object::mergeObjects(volume_, mountObj);
   }

private:
   json::Object& volume_;
};

struct KubernetesPersistentVolumeClaimMount
{
   KubernetesPersistentVolumeClaimMount() {}
   KubernetesPersistentVolumeClaimMount(const std::string& claimName) :
      claimName(claimName) {}

   static core::Error fromJson(const core::json::Object& json,
                               KubernetesPersistentVolumeClaimMount* pOut)
   {
      return json::readObject(json,
                              "claimName", pOut->claimName);
   }

   core::json::Object toJson() const
   {
      json::Object object;
      object["claimName"] = claimName;
      return object;
   }

   std::string claimName;
};

// encoding into dns acceptable format
// needed for most string identifiers in the kubernetes api
// we choose hex because it is only alphanumeric
std::string hexEncode(const std::string& str)
{
   std::string hexStr = boost::algorithm::hex(str);

   // kubernetes requires the letters be lowercase
   boost::algorithm::to_lower(hexStr);

   return hexStr;
}

std::string generateId()
{
   // generate random bytes
   std::vector<unsigned char> random;
   core::system::crypto::random(16, random);

   // turn them into a base64 encoded string
   std::string id;
   core::system::crypto::base64Encode(random, id);

   // convert the base64 string into hex encoding
   return hexEncode(id);
}

std::string formatName(const std::string& name,
                       size_t maxSize)
{
   // ensure name is well-formed
   // it may only consist of lower case alphanumerics, '-', and '.'

   // replace all spaces and underscores with dashes
   std::string modifiedName = name;
   boost::replace_all(modifiedName, " ", "-");
   boost::replace_all(modifiedName, "_", "-");

   // transform to lower case
   boost::to_lower(modifiedName);

   // remove non alphanumeric characters (except dashes)
   boost::regex regex("[^\\w-]+");
   modifiedName = boost::regex_replace(modifiedName, regex, "");

   // concat the name to the max allowed size
   if (modifiedName.size() > maxSize)
      modifiedName = modifiedName.substr(0, maxSize);

   return modifiedName;
}

} // anonymous namespace

Error kubernetesTimeToPTime(const std::string& kubernetesTimeStr,
                            boost::posix_time::ptime* pOutTime)
{
   if (!date_time::parseUtcTimeFromFormatString(kubernetesTimeStr,
                                                "%Y-%m-%dT%H:%M:%SZ",
                                                pOutTime))
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);

   return Success();
}

const char* kubernetesPhaseToJobStatus(const std::string phase)
{
   // phase can be one of Pending, Running, Succeeded, Failed, Unknown
   if (phase == "Pending" || phase == "Unknown")
      return Job::Status::Pending;

   if (phase == "Running")
      return Job::Status::Running;

   if (phase == "Succeeded" || phase == "Failed")
      return Job::Status::Finished;

   return Job::Status::Pending;
}

void jobToKubernetesServiceObject(JobPtr pJob,
                                  json::Object* pKubernetesServiceObj)
{
   // get kubernetes uid for the job
   std::string serviceName;
   auto iter = pJob->miscData.find(kKubernetesUid);
   if (iter == pJob->miscData.end())
   {
      // we somehow don't have the information we need
      // fall back to generating the service name from the job name
      LOG_WARNING_MESSAGE("Missing Kubernetes UID for job " + pJob->id + " - falling back "
                          "to non-unique service name generation based on job name");

      std::string servicePrefix = "service-";
      std::string jobId = formatName(pJob->id, kMaxJobNameLength - servicePrefix.size());
      std::string serviceName = servicePrefix+ jobId;
   }
   else
   {
      serviceName = "service-" + boost::any_cast<const std::string&>(iter->second);
   }

   json::Object& kubeService = *pKubernetesServiceObj;
   kubeService["apiVersion"] = "v1";
   kubeService["kind"] = "Service";

   json::Object serviceMetadata;
   serviceMetadata["name"] = serviceName;

   json::Object serviceLabels;
   serviceLabels["job-name"] = pJob->id;
   serviceMetadata["labels"] = serviceLabels;

   kubeService["metadata"] = serviceMetadata;

   json::Object serviceSpec;

   // build exposed ports
   json::Array ports;
   for (size_t i = 0; i < pJob->exposedPorts.size(); ++i)
   {
      const ExposedPort& exposedPort = pJob->exposedPorts.at(i);

      if (!exposedPort.publishedPort)
      {
         json::Object port;

         port["name"] = "port" + safe_convert::numberToString(i);
         port["protocol"] = exposedPort.protocol;
         port["port"] = exposedPort.targetPort;
         port["targetPort"] = exposedPort.targetPort;

         ports.push_back(port);
      }
   }
   serviceSpec["ports"] = ports;

   json::Object selector;
   selector["job-name"] = pJob->id;
   serviceSpec["selector"] = selector;

   serviceSpec["clusterIP"] = std::string(); // filled in by kubernetes
   serviceSpec["type"] = "NodePort";

   kubeService["spec"] = serviceSpec;
}

Error fillJobWithKubernetesServiceData(JobPtr pJob,
                                       const json::Object& kubernetesService)
{
   json::Object spec;
   Error error = json::readObject(kubernetesService, "spec", spec);
   if (error)
      return error;

   json::Array ports;
   error = json::readObject(spec, "ports", ports);
   if (error)
      return error;

   for (const json::Value& val : ports)
   {
      if (!val.isObject())
         continue;

      const json::Object& port = val.getObject();
      int targetPort, nodePort;
      std::string protocol;
      error = json::readObject(port,
                               "targetPort", targetPort,
                               "nodePort", nodePort,
                               "protocol", protocol);
      if (error)
         return error;

      bool existingPort = false;
      for (ExposedPort& exposedPort : pJob->exposedPorts)
      {
         if (exposedPort.targetPort == targetPort)
         {
            existingPort = true;
            exposedPort.publishedPort = nodePort;
            break;
         }
      }

      if (!existingPort)
      {
         pJob->exposedPorts.emplace_back(targetPort, nodePort, protocol);
      }
   }

   return Success();
}

Error jobToKubernetesJobObject(JobPtr pJob,
                               double cpuRequestRatio,
                               double memoryRequestRatio,
                               json::Object* pKubernetesJobObj)
{
   // jobs are keyed by name in kubernetes
   // in the launcher, jobs are keyed by a unique id
   // simply pass the unique id as the job name to kubernetes
   std::string jobNamePrefix = formatName(pJob->name, kMaxJobNameLength - 1) + "-";

   json::Object& kubeJob = *pKubernetesJobObj;
   kubeJob["apiVersion"] = "batch/v1";
   kubeJob["kind"] = "Job";

   json::Object jobMetadata;
   jobMetadata["generateName"] = jobNamePrefix;
   kubeJob["metadata"] = jobMetadata;

   json::Object jobSpec;
   jobSpec["backoffLimit"] = 0; // do not rerun failed jobs

   json::Object jobTemplate;
   json::Object jobTemplateMetadata;

   // build job annotations - allows us to store whatever data
   // with whatever size we want on a kubernetes job object
   json::Object jobAnnotations;
   const std::vector<std::string>& tags = pJob->tags;
   for (size_t i = 0; i < tags.size(); ++i)
   {
      std::string tagName = "USER_TAG_" + safe_convert::numberToString(i);
      jobAnnotations[tagName] = tags.at(i);
   }

   jobAnnotations["stdin"] = pJob->stdin;
   jobAnnotations["user"] = pJob->user;
   jobAnnotations["name"] = pJob->name;

   // store list of desired service ports
   json::Array exposedPorts;
   for (const ExposedPort& exposedPort : pJob->exposedPorts)
   {
      // port is only a service port if it's to be dynamically mapped
      // otherwise, it is directly exposed via the container spec
      if (!exposedPort.publishedPort)
         exposedPorts.push_back(exposedPort.toJson());
   }
   jobAnnotations["service_ports"] = exposedPorts.write();

   jobTemplateMetadata["annotations"] = jobAnnotations;
   jobTemplateMetadata["generateName"] = jobNamePrefix;

   jobTemplate["metadata"] = jobTemplateMetadata;

   json::Object jobTemplateSpec;
   jobTemplateSpec["nodeName"] = pJob->host;
   jobTemplateSpec["restartPolicy"] = "Never";

   // build volumes and volume mounts
   const std::vector<Mount>& mounts = pJob->mounts;
   json::Array volumes;
   json::Array volumeMounts;

   for (size_t i = 0; i < mounts.size(); ++i)
   {
      const Mount& mount = mounts.at(i);

      json::Object volume;
      json::Object volumeMount;

      volumeMount["mountPath"] = mount.mountPath;

      volumeMount["name"] = "mount" + safe_convert::numberToString(i);
      volumeMount["readOnly"] = mount.readOnly;

      volume["name"] = volumeMount["name"].getString();

      if (mount.mountSource.mount.has_value())
      {
         // transform standard mounts
         boost::apply_visitor(MountVisitor(volume), mount.mountSource.mount.get());
      }
      else
      {
         // transform kubernetes specific mounts
         if (mount.mountSource.type == "kubernetesPersistentVolumeClaim")
         {
            KubernetesPersistentVolumeClaimMount claimMount;
            Error error = KubernetesPersistentVolumeClaimMount::fromJson(mount.mountSource.source, &claimMount);
            if (error)
            {
               error.addProperty("description", "Invalid KubernetesPersistentVolumeClaim mountSource");
               return error;
            }

            volume["persistentVolumeClaim"] = claimMount.toJson();
         }
         else
         {
            LOG_WARNING_MESSAGE("Ignoring unknown volume type: " + mount.mountSource.type);
            continue;
         }
      }

      volumes.push_back(volume);
      volumeMounts.push_back(volumeMount);
   }

   jobTemplateSpec["volumes"] = volumes;

   // build container
   json::Array containers;
   json::Object container;
   container["name"] = generateId();
   container["image"] = pJob->container.get().image;

   bool shellCommand = !pJob->command.empty();
   std::string command = shellCommand ? pJob->command : pJob->exe;
   if (!command.empty())
   {
      json::Array commandArray;

      if (shellCommand)
      {
         // shell command - wrap in /bin/sh
         commandArray.push_back(json::Value("/bin/sh"));
      }
      else
      {
         // exe - simply forward it as it was received
         commandArray.push_back(json::Value(command));
      }

      container["command"] = commandArray;
   }

   container["stdin"] = !pJob->stdin.empty();
   container["stdinOnce"] = true;
   container["workingDir"] = pJob->workingDirectory;

   // build container args
   const std::vector<std::string>& jobArgs = pJob->args;
   json::Array argsArray;
   if (shellCommand)
   {
      // shell command - pass as shell arguemtns
      argsArray.push_back(json::Value("-c"));

      std::string shellCommand = command;
      std::string commandArgs = boost::algorithm::join(jobArgs, " ");
      if (!commandArgs.empty())
         shellCommand += " " + commandArgs;

      argsArray.push_back(json::Value(shellCommand));
   }
   else
   {
      // exe - forward args as is
      for (const std::string& arg : jobArgs)
         argsArray.push_back(json::Value(arg));
   }
   container["args"] = argsArray;

   // build container environment
   const std::vector<std::pair<std::string, std::string> >& environment = pJob->environment;
   json::Array envArray;
   for (const std::pair<std::string, std::string>& env : environment)
   {
      json::Object envObj;
      envObj["name"] = env.first;
      envObj["value"] = env.second;
      envArray.push_back(envObj);
   }

   // build container secrets (which is tacked onto the environment)
   // secrets gauranteed to be well-formed since we are past upstream validation
   for (const JobConfig& config : pJob->config)
   {
      if (config.name == "secret")
      {
         std::string packedSecret = config.value;

         std::vector<std::string> unpackedSecret;
         boost::split(unpackedSecret, packedSecret, boost::is_any_of(":"));

         json::Object envObj;
         envObj["name"] = unpackedSecret[2];

         json::Object secretKeyRef;
         secretKeyRef["name"] =  unpackedSecret[0];
         secretKeyRef["key"] = unpackedSecret[1];

         json::Object valueFrom;
         valueFrom["secretKeyRef"] = secretKeyRef;

         envObj["valueFrom"] = valueFrom;
         envArray.push_back(envObj);
      }
   }

   container["env"] = envArray;

   // build container ports
   json::Array portsArray;
   for (const ExposedPort& port : pJob->exposedPorts)
   {
      // do not directly expose any ports that have no static mapping
      // this will have to be done later via creation of a service
      if (!port.publishedPort)
         continue;

      json::Object portObj;
      portObj["containerPort"] = port.targetPort;
      portObj["hostPort"] = port.publishedPort.get();
      portsArray.push_back(portObj);
   }
   container["ports"] = portsArray;

   // build container resource requests and limits
   const std::vector<ResourceLimit>& resourceLimits = pJob->resourceLimits;
   json::Object resources;
   json::Object limits;
   json::Object requests;
   for (const ResourceLimit& limit : resourceLimits)
   {
      if (limit.type == ResourceLimit::Type::CpuCount)
      {
         limits["cpu"] = limit.value;

         if (cpuRequestRatio != 1.0)
         {
            double cpuRequest = safe_convert::stringTo(limit.value, 0.0) * cpuRequestRatio;
            if (cpuRequest != 0.0)
               requests["cpu"] = safe_convert::numberToString(cpuRequest);
         }
      }
      else if (limit.type == ResourceLimit::Type::Memory)
      {
         // all memory resource limit values are indicated in MB
         limits["memory"] = limit.value + "M";

         if (memoryRequestRatio != 1.0)
         {
            double memoryRequest = safe_convert::stringTo(limit.value, 0.0) * memoryRequestRatio;
            if (memoryRequest != 0.0)
               requests["memory"] = safe_convert::numberToString(memoryRequest) + "M";
         }
      }
      else if (limit.type == kNvidiaGpuResourceType)
      {
         // from the docs, it looks like GPU resources are specified as ints instead
         // of the typical string representation
         int val = safe_convert::stringTo<int>(limit.value, 0);
         if (val != 0)
            limits["nvidia.com/gpu"] = val;
      }
      else if (limit.type == kAmdGpuResourceType)
      {
         int val = safe_convert::stringTo<int>(limit.value, 0);
         if (val != 0)
            limits["amd.com/gpu"] = val;
      }
   }
   if (!requests.isEmpty())
      resources["requests"] = requests;
   resources["limits"] = limits;
   container["resources"] = resources;

   container["volumeMounts"] = volumeMounts;
   containers.push_back(container);
   jobTemplateSpec["containers"] = containers;

   // build job placement constraints (node selector)
   json::Object nodeSelector;
   for (const PlacementConstraint& constraint : pJob->placementConstraints)
   {
      nodeSelector[constraint.name] = constraint.value;
   }
   if (!nodeSelector.isEmpty())
      jobTemplateSpec["nodeSelector"] = nodeSelector;

   // build security context (container user)
   json::Object securityContext;
   if (pJob->container.get().runAsUserId)
      securityContext["runAsUser"] = pJob->container.get().runAsUserId.get();
   if (pJob->container.get().runAsGroupId)
      securityContext["runAsGroup"] = pJob->container.get().runAsGroupId.get();
   if (!pJob->container.get().supplementalGroupIds.empty())
      securityContext["supplementalGroups"] = json::toJsonArray(pJob->container.get().supplementalGroupIds);
   if (!securityContext.isEmpty())
      jobTemplateSpec["securityContext"] = securityContext;

   jobTemplate["spec"] = jobTemplateSpec;
   jobSpec["template"] = jobTemplate;
   kubeJob["spec"] = jobSpec;

   util::debugLog([=](){ return "Constructed kubernetes job: " + kubeJob.write(); });
   return Success();
}

Error infoFromKubernetesJobResponse(const json::Object& kubernetesResponse,
                                    std::string* pJobName,
                                    std::string* pUid,
                                    boost::posix_time::ptime* pCreationTime)
{
   json::Object jobMetadata;
   Error error = json::readObject(kubernetesResponse, "metadata", jobMetadata);
   if (error)
      return error;

   std::string creationTime;
   error = json::readObject(jobMetadata,
                            "name", *pJobName,
                            "uid", *pUid,
                            "creationTimestamp", creationTime);
   if (error)
      return error;

   return kubernetesTimeToPTime(creationTime, pCreationTime);
}

Error kubernetesJobObjectToJob(const json::Object& kubernetesJobObj,
                               JobPtr* ppJob)
{
   JobPtr pJob = boost::make_shared<Job>();

   // construct an empty container for the job
   // we do this now because the job MUST have a container
   pJob->container = Container();

   json::Object jobMetadata;
   Error error = json::readObject(kubernetesJobObj, "metadata", jobMetadata);
   if (error)
      return error;

   std::string creationTime;
   std::string uid;
   error = json::readObject(jobMetadata,
                            "name", pJob->id,
                            "creationTimestamp", creationTime,
                            "uid", uid);
   if (error)
      return error;

   pJob->miscData[kKubernetesUid] = uid;

   error = kubernetesTimeToPTime(creationTime, &pJob->submissionTime);
   if (error)
      return error;

   json::Object jobSpec;
   error = json::readObject(kubernetesJobObj, "spec", jobSpec);
   if (error)
      return error;

   json::Object jobTemplate;
   error = json::readObject(jobSpec, "template", jobTemplate);
   if (error)
      return error;

   json::Object jobTemplateMetadata;
   error = json::readObject(jobTemplate, "metadata", jobTemplateMetadata);
   if (error)
      return error;

   json::Object jobAnnotations;
   error = json::readObject(jobTemplateMetadata, "annotations", jobAnnotations);
   if (error)
      return error;

   for (const json::Object::Member& member : jobAnnotations)
   {
      if (!member.getValue().isString())
         continue;

      if (member.getName().find("USER_TAG") == 0)
      {
         pJob->tags.push_back(member.getValue().getString());
      }
      else if (member.getName() == "user")
      {
         pJob->user = member.getValue().getString();
      }
      else if (member.getName() == "name")
      {
         pJob->name = member.getValue().getString();
      }
      else if (member.getName() == "stdin")
      {
         pJob->stdin = member.getValue().getString();
      }
      else if (member.getName() == "service_ports")
      {
         const std::string& portsStr = member.getValue().getString();

         json::Value ports;
         if (ports.parse(portsStr) ||
             !ports.isArray())
         {
            LOG_ERROR_MESSAGE("Invalid service_ports annotation: " + portsStr);
            continue;
         }

         const json::Array& portsArray = ports.getArray();

         for (const json::Value& value : portsArray)
         {
            if (!value.isObject())
            {
               LOG_ERROR_MESSAGE("Could not read exposed port from Kubernetes job object: " +
                                 value.write());
               continue;
            }

            ExposedPort exposedPort;
            Error error = ExposedPort::fromJson(value.getObject(), &exposedPort);
            if (error)
            {
               LOG_ERROR_MESSAGE("Could not read exposed port from kubernetes job object: " +
                                 value.write());
               continue;
            }

            pJob->exposedPorts.push_back(exposedPort);
         }
      }
   }

   json::Object jobTemplateSpec;
   error = json::readObject(jobTemplate, "spec", jobTemplateSpec);
   if (error)
      return error;

   json::Array jobVolumes;
   error = json::getOptionalParam(jobTemplateSpec, "volumes", json::Array(), &jobVolumes);
   if (error)
      return error;

   std::map<std::string, Mount> mounts;
   for (const json::Value& val : jobVolumes)
   {
      if (!val.isObject())
         continue;

      const json::Object& volume = val.getObject();

      std::string name;
      error = json::readObject(volume, "name", name);
      if (error)
         return error;

      json::Object hostPath;
      error = json::getOptionalParam(volume, "hostPath", json::Object(), &hostPath);
      if (error)
         return error;

      json::Object nfs;
      error = json::getOptionalParam(volume, "nfs", json::Object(), &nfs);
      if (error)
         return error;

      json::Object cephfs;
      error = json::getOptionalParam(volume, "cephfs", json::Object(), &cephfs);
      if (error)
         return error;

      json::Object glusterfs;
      error = json::getOptionalParam(volume, "glusterfs", json::Object(), &glusterfs);
      if (error)
         return error;

      json::Object azureFile;
      error = json::getOptionalParam(volume, "azureFile", json::Object(), &azureFile);
      if (error)
         return error;

      json::Object persistentVolumeClaim;
      error = json::getOptionalParam(volume, "persistentVolumeClaim", json::Object(), &persistentVolumeClaim);
      if (error)
         return error;

      if (!hostPath.isEmpty())
      {
         Mount mount;
         HostMount hMount;

         error = json::readObject(hostPath, "path", hMount.path);
         if (error)
            return error;

         mount.mountSource = MountSource(hMount);
         mounts[name] = mount;
      }
      else if (!nfs.isEmpty())
      {
         Mount mount;
         NfsMount nfsMount;

         error = json::readObject(nfs,
                                  "path", nfsMount.path,
                                  "server", nfsMount.host);
         if (error)
            return error;

         mount.mountSource = MountSource(nfsMount);
         mounts[name] = mount;
      }
      else if (!cephfs.isEmpty())
      {
         Mount mount;
         CephFsMount cephFsMount;

         error = json::readObject(cephfs,
                                  "monitors", cephFsMount.monitors);
         if (error)
            return error;

         error = json::getOptionalParam(cephfs, "path", std::string(), &cephFsMount.path);
         if (error)
            return error;

         error = json::getOptionalParam(cephfs, "user", std::string(), &cephFsMount.user);
         if (error)
            return error;

         error = json::getOptionalParam(cephfs, "secretFile", std::string(), &cephFsMount.secretFile);
         if (error)
            return error;

         error = json::getOptionalParam(cephfs, "secretRef", std::string(), &cephFsMount.secretRef);
         if (error)
            return error;

         mount.mountSource = MountSource(cephFsMount);
         mounts[name] = mount;
      }
      else if (!glusterfs.isEmpty())
      {
         Mount mount;
         GlusterFsMount glusterFsMount;

         error = json::readObject(glusterfs,
                                  "endpoints", glusterFsMount.endpoints,
                                  "path", glusterFsMount.path);
         if (error)
            return error;

         mount.mountSource = MountSource(glusterFsMount);
         mounts[name] = mount;
      }
      else if (!azureFile.isEmpty())
      {
         Mount mount;
         AzureFileMount azureFileMount;

         error = json::readObject(azureFile,
                                  "secretName", azureFileMount.secretName,
                                  "shareName", azureFileMount.shareName);
         if (error)
            return error;

         mount.mountSource = MountSource(azureFileMount);
         mounts[name] = mount;
      }
      else if (!persistentVolumeClaim.isEmpty())
      {
         Mount mount;
         KubernetesPersistentVolumeClaimMount claimMount;

         error = json::readObject(persistentVolumeClaim,
                                  "claimName", claimMount.claimName);
         if (error)
            return error;

         mount.mountSource = MountSource("kubernetesPersistentVolumeClaim", persistentVolumeClaim);
         mounts[name] = mount;
      }
      else
      {
         // the mount type was not understood - construct this as a passthrough mount
         Mount mount;
         PassthroughMount passthroughMount;

         // iterate the members on this volume until we find an object - that is our inner mount object
         for (const auto& member : volume)
         {
            if (!member.getValue().isObject())
               continue;

            json::Value memberValue = member.getValue().clone();
            json::Object mountObj;
            mountObj[member.getName()] = memberValue.getValue<json::Object>();
            passthroughMount.mountObj = mountObj;

            mount.mountSource = MountSource(passthroughMount);
            mounts[name] = mount;
            break;
         }
      }
   }

   json::Object securityContext;
   error = json::getOptionalParam(jobTemplateSpec, "securityContext", json::Object(), &securityContext);
   if (error)
      return error;

   if (!securityContext.isEmpty())
   {
      int runAsUser;
      error = json::getOptionalParam(securityContext, "runAsUser", 0, &runAsUser);
      if (error)
         return error;

      int runAsGroup;
      error = json::getOptionalParam(securityContext, "runAsGroup", 0, &runAsGroup);
      if (error)
         return error;

      json::Array supplementalGroups;
      error = json::getOptionalParam(securityContext,
                                     "supplementalGroups",
                                     json::Array(),
                                     &supplementalGroups);
      if (error)
         return error;

      if (runAsUser != 0)
         pJob->container.get().runAsUserId = runAsUser;
      if (runAsGroup != 0)
         pJob->container.get().runAsGroupId = runAsGroup;
      if (!supplementalGroups.isEmpty())
         supplementalGroups.toVectorInt(pJob->container.get().supplementalGroupIds);
   }

   json::Object nodeSelector;
   error = json::getOptionalParam(jobTemplateSpec, "nodeSelector", json::Object(), &nodeSelector);
   if (error)
      return error;

   for (const json::Object::Member& member : nodeSelector)
   {
      if (!member.getValue().isString())
      {
         LOG_ERROR_MESSAGE("Invalid nodeSelector value: " + member.getValue().write());
         continue;
      }

      std::string constraintValue = member.getValue().getString();
      pJob->placementConstraints.emplace_back(member.getName(), std::move(constraintValue));
   }

   json::Array containers;
   error = json::readObject(jobTemplateSpec, "containers", containers);
   if (error)
      return error;

   if (containers.getSize() > 0)
   {
      const json::Value& val = containers.getValueAt(0);
      if (val.isObject())
      {
         const json::Object& container = val.getObject();

         json::Array commandArray, args;
         error = json::readObject(container,
                                  "image", pJob->container.get().image);
         if (error)
            return error;

         error = json::getOptionalParam(container, "workingDir", std::string(), &pJob->workingDirectory);
         if (error)
            return error;

         error = json::getOptionalParam(container, "command", json::Array(), &commandArray);
         if (error)
            return error;

         error = json::getOptionalParam(container, "args", json::Array(), &args);
         if (error)
            return error;

         if (commandArray.getSize() > 0)
         {
            const json::Value& commandVal = commandArray.getValueAt(0);
            if (commandVal.isString())
            {
               const std::string& command = commandVal.getString();

               std::vector<std::string> jobArgs;
               for (const json::Value& arg : args)
               {
                  if (arg.isString())
                     jobArgs.push_back(arg.getString());
               }

               // convert the job type to command if it's a shell command
               // since we support command (indicating a shell command)
               // and exe (indicating a specific exe to run)
               if (command == "/bin/sh" &&
                   jobArgs.size() == 2 &&
                   jobArgs.at(0) == "-c")
               {
                  pJob->command = jobArgs.at(1);
               }
               else
               {
                  pJob->exe = command;
                  pJob->args = jobArgs;
               }
            }
         }

         json::Array volumeMounts;
         error = json::getOptionalParam(container, "volumeMounts", json::Array(), &volumeMounts);
         if (error)
            return error;

         for (const json::Value& val : volumeMounts)
         {
            if (!val.isObject())
               continue;

            const json::Object& volumeMount = val.getObject();

            std::string name, mountPath;
            error = json::readObject(volumeMount,
                                     "name", name,
                                     "mountPath", mountPath);
            if (error)
               return error;

            auto iter = mounts.find(name);
            if (iter == mounts.end())
               continue;

            bool readOnly = false;
            error = json::getOptionalParam(volumeMount, "readOnly", false, &readOnly);
            if (error)
               return error;

            Mount& mount = iter->second;
            mount.mountPath = mountPath;
            mount.readOnly = readOnly;
         }

         json::Array ports;
         error = json::getOptionalParam(container, "ports", json::Array(), &ports);
         if (error)
            return error;

         for (const json::Value& val : ports)
         {
            if (!val.isObject())
               continue;

            const json::Object& port = val.getObject();

            int hostPort, containerPort;
            std::string protocol;
            error = json::readObject(port,
                                     "containerPort", containerPort,
                                     "protocol", protocol);
            if (error)
               return error;

            error = json::getOptionalParam(port, "hostPort", containerPort, &hostPort);
            if (error)
               return error;

            pJob->exposedPorts.emplace_back(hostPort, containerPort, protocol);
         }

         for (const std::pair<std::string, Mount>& pair : mounts)
            pJob->mounts.push_back(pair.second);

         json::Array env;
         error = json::getOptionalParam(container, "env", json::Array(), &env);
         if (error)
            return error;

         for (const json::Value& val : env)
         {
            if (!val.isObject())
               continue;

            const json::Object& envObj = val.getObject();

            std::string name;
            error = json::readObject(envObj,
                                     "name", name);

            if (error)
               return error;

            // environment variable can either be a regular env var or a secret
            std::string value;
            error = json::getOptionalParam(envObj, "value", std::string(), &value);
            if (error)
               return error;

            if (!value.empty())
            {
               // regular env var
               pJob->environment.emplace_back(name, value);
            }
            else
            {
               // secret
               json::Object valueFrom;
               error = json::readObject(envObj,
                                        "valueFrom", valueFrom);
               if (error)
                  return error;

               json::Object secretKeyRef;
               error = json::readObject(valueFrom,
                                        "secretKeyRef", secretKeyRef);
               if (error)
                  return error;

               std::string secretKeyName, key;
               error = json::readObject(secretKeyRef,
                                        "name", secretKeyName,
                                        "key", key);
               if (error)
                  return error;

               pJob->config.push_back(JobConfig("secret", std::string(), secretKeyName + ":" + key + ":" + name));
            }
         }

         json::Object resources;
         error = json::getOptionalParam(container, "resources", json::Object(), &resources);
         if (error)
            return error;

         json::Object limits;
         error = json::getOptionalParam(resources, "limits", json::Object(), &limits);
         if (error)
            return error;

         std::string cpu, memory;
         error = json::getOptionalParam(limits, "cpu", std::string(), &cpu);
         if (error)
            return error;
         error = json::getOptionalParam(limits, "memory", std::string(), &memory);
         if (error)
            return error;

         if (!cpu.empty())
         {
            pJob->resourceLimits.emplace_back(ResourceLimit::Type::CpuCount, cpu);
         }

         if (!memory.empty())
         {
            // remove the M specifier from the resource limit since
            // memory is always measured in MB
            boost::trim_right_if(memory, boost::is_any_of("M"));
            pJob->resourceLimits.emplace_back(ResourceLimit::Type::Memory, memory);
         }

         std::string nvidiaGpu, amdGpu;
         error = json::getOptionalParam(limits, "nvidia.com/gpu", std::string(), &nvidiaGpu);
         if (error)
            return error;
         error = json::getOptionalParam(limits, "amd.com/gpu", std::string(), &amdGpu);
         if (error)
            return error;

         if (!nvidiaGpu.empty())
         {
            pJob->resourceLimits.emplace_back(kNvidiaGpuResourceType, nvidiaGpu);
         }

         if (!amdGpu.empty())
         {
            pJob->resourceLimits.emplace_back(kAmdGpuResourceType, amdGpu);
         }
      }
   }

   json::Object status;
   error = json::getOptionalParam(kubernetesJobObj, "status", json::Object(), &status);
   if (error)
      return error;

   if (!status.isEmpty())
   {
      json::Array conditions;
      error = json::getOptionalParam(status, "conditions", json::Array(), &conditions);
      if (error)
         return error;

      if (conditions.getSize() > 0)
      {
         boost::posix_time::ptime latestTransitionTime;

         for (const json::Value& val : conditions)
         {
            if (!val.isObject())
               continue;

            const json::Object& condition = val.getObject();

            std::string type;
            error = json::readObject(condition,
                                     "type", type);
            if (error)
               return error;

            std::string lastTransitionTime;
            error = json::getOptionalParam(condition,
                                           "lastTransitionTime",
                                           std::string(),
                                           &lastTransitionTime);
            if (error)
               return error;

            // skip this condition if there was no lastTransitionTime since
            // we do not know when it became applicable
            if (lastTransitionTime.empty())
               continue;

            if (type == "Failed" || type == "Complete")
               pJob->status = Job::Status::Finished;

            std::string message;
            error = json::getOptionalParam(condition, "message", std::string(), &message);
            if (error)
               return error;

            boost::posix_time::ptime transitionTime;
            error = kubernetesTimeToPTime(lastTransitionTime, &transitionTime);
            if (error)
               return error;

            if (latestTransitionTime.is_not_a_date_time() ||
                transitionTime > latestTransitionTime)
            {
               pJob->statusMessage = message;
               latestTransitionTime = transitionTime;
            }
         }

         pJob->lastUpdateTime = latestTransitionTime;
      }
      else
      {
         int active;
         error = json::getOptionalParam(status, "active", 0, &active);
         if (error)
            return error;

         std::string startTime;
         error = json::readObject(status, "startTime", startTime);
         if (error)
            return error;

         error = kubernetesTimeToPTime(startTime, &pJob->lastUpdateTime);
         if (error)
            return error;
      }
   }

   // if we weren't able to determine the status of the job based on the job object alone,
   // simply mark it as Pending. This will be updated by the pod status updater as the job
   // actually changes status (as statuses are primarily pod-level)
   if (pJob->status.empty())
      pJob->status = Job::Status::Pending;

   *ppJob = pJob;
   return Success();
}

Error getNameFromKubernetesObject(const json::Object& pod, std::string* pOut)
{
   json::Object metadata;
   Error error = json::readObject(pod, "metadata", metadata);
   if (error)
      return error;

   return json::readObject(metadata, "name", *pOut);
}

Error getJobNameFromKubernetesObject(const json::Object& object,
                                     std::string* pOut)
{
   json::Object metadata;
   Error error = json::readObject(object, "metadata", metadata);
   if (error)
      return error;

   json::Object labels;
   error = json::readObject(metadata, "labels", labels);
   if (error)
      return error;

   return json::readObject(labels, "job-name", *pOut);
}

double getKubernetesMultiplier(const std::string& multiplierStr)
{
   static std::map<std::string, double> multipliers =
   {
      {"K", 1.E3}, {"M", 1.E6}, {"G", 1.E9}, {"T", 1.E12}, {"P", 1.E15}, {"E", 1.E18},
      {"Ki", std::pow(2.0, 10.0)}, {"Mi", std::pow(2.0, 20.0)}, {"Gi", std::pow(2.0, 30.0)},
      {"Ti", std::pow(2.0, 40.0)}, {"Pi", std::pow(2.0, 50.0)}, {"Ei", std::pow(2.0, 60.0)}
   };

   auto iter = multipliers.find(multiplierStr);
   if (iter == multipliers.end())
      return 0.0;

   return iter->second;
}

int getKubernetesWindow(const std::string& windowStr)
{
   static const int DEFAULT_WINDOW_SECONDS = 30;

   // valid window ex: 10m30s
   boost::regex re("^(?:([\\d]+)[m])?(?:([\\d]+)[s]){1}$");
   boost::smatch matches;
   if (boost::regex_match(windowStr, matches, re))
   {
      int minutes = safe_convert::stringTo(matches[1], 0);
      int seconds = safe_convert::stringTo(matches[2], 0);

      return (minutes * 60) + seconds;
   }

   return DEFAULT_WINDOW_SECONDS;
}

std::vector<std::string> getIpAddressesForNode(const json::Array& nodes,
                                               const std::string& nodeAddress)
{
   for (const json::Value& nodeValue : nodes)
   {
      if (!nodeValue.isObject())
         continue;

      const json::Object& nodeObj = nodeValue.getObject();

      json::Object status;
      Error error = json::readObject(nodeObj,
                                     "status", status);
      if (error)
      {
         LOG_ERROR(error);
         continue;
      }

      json::Array addresses;
      error = json::readObject(status,
                               "addresses", addresses);
      if (error)
      {
         LOG_ERROR(error);
         continue;
      }

      // check to see if any of the addresses match the node address we have
      bool match = false;
      std::vector<std::string> ipAddresses;
      for (const json::Value& addressValue : addresses)
      {
         if (!addressValue.isObject())
            continue;

         const json::Object& addressObject = addressValue.getObject();

         std::string type, address;
         error = json::readObject(addressObject,
                                  "type", type,
                                  "address", address);

         // skip hostnames - we are only interested in IP addresses
         if (type == "Hostname")
            continue;

         ipAddresses.push_back(address);
         if (address == nodeAddress)
            match = true;
      }

      if (match)
         return ipAddresses;
   }

   // no match found - simply return the address we already have
   return std::vector<std::string> { nodeAddress };
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
