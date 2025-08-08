/*
 * Job.hpp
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

#ifndef LAUNCHER_IMPLS_JOB_HPP
#define LAUNCHER_IMPLS_JOB_HPP

#include <string>
#include <vector>

#include <boost/any.hpp>
#include <boost/optional/optional_io.hpp>
#include <boost/thread.hpp>
#include <boost/variant.hpp>

#include <core/json/JsonRpc.hpp>
#include <shared_core/Error.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

struct ExposedPort
{
   ExposedPort(int targetPort = 0,
               boost::optional<int> publishedPort = boost::none,
               const std::string& protocol = "TCP") :
       targetPort(targetPort), publishedPort(publishedPort), protocol(protocol)
   {
   }

   static core::Error fromJson(const core::json::Object& json, ExposedPort* pOut);

   core::json::Object toJson() const;

   int targetPort;
   boost::optional<int> publishedPort;
   std::string protocol;
};

struct HostMount
{
   HostMount() {}

   HostMount(const std::string& path) : path(path) {}

   static core::Error fromJson(const core::json::Object& json, HostMount* pOut);

   core::json::Object toJson() const;

   std::string path;
};

struct NfsMount
{
   NfsMount() {}

   NfsMount(const std::string& host, const std::string& path) : host(host), path(path) {}

   static core::Error fromJson(const core::json::Object& json, NfsMount* pOut);

   core::json::Object toJson() const;

   std::string host;
   std::string path;
};

struct CephFsMount
{
   CephFsMount() {}

   CephFsMount(const std::vector<std::string>& monitors,
               const std::string& path,
               const std::string& user,
               const std::string& secretFile,
               const std::string& secretRef) :
       monitors(monitors), path(path), user(user), secretFile(secretFile), secretRef(secretRef)
   {
   }

   static core::Error fromJson(const core::json::Object& json, CephFsMount* pOut);

   core::json::Object toJson() const;

   std::vector<std::string> monitors;
   std::string path;
   std::string user;
   std::string secretFile;
   std::string secretRef;
};

struct GlusterFsMount
{
   GlusterFsMount() {}

   GlusterFsMount(const std::string& endpoints, const std::string& path) : endpoints(endpoints), path(path) {}

   static core::Error fromJson(const core::json::Object& json, GlusterFsMount* pOut);

   core::json::Object toJson() const;

   std::string endpoints;
   std::string path;
};

struct AzureFileMount
{
   AzureFileMount() {}

   AzureFileMount(const std::string& secretName, const std::string& shareName) :
       secretName(secretName), shareName(shareName)
   {
   }

   static core::Error fromJson(const core::json::Object& json, AzureFileMount* pOut);

   core::json::Object toJson() const;

   std::string secretName;
   std::string shareName;
};

struct PassthroughMount
{
   PassthroughMount() {}

   PassthroughMount(const core::json::Object& mountObj) : mountObj(mountObj) {}

   static core::Error fromJson(const core::json::Object& json, PassthroughMount* pOut)
   {
      pOut->mountObj = json;
      return core::Success();
   }

   core::json::Object toJson() const { return mountObj; }

   core::json::Object mountObj;
};

typedef boost::variant<HostMount, NfsMount, CephFsMount, GlusterFsMount, AzureFileMount, PassthroughMount>
   CommonMountSource;

struct MountSource
{
   MountSource();

   MountSource(const std::string& type, const core::json::Object& source);

   MountSource(const CommonMountSource& mountSource);

   static core::Error fromJson(const core::json::Object& json, MountSource* pOut);

   core::json::Object toJson() const;

   std::string type;
   core::json::Object source;

   boost::optional<core::Error> error;
   boost::optional<CommonMountSource> mount;
};

struct Mount
{
   Mount() : readOnly(false) {}

   Mount(const std::string& mountPath, bool readOnly, const MountSource& mountSource) :
       mountPath(mountPath), readOnly(readOnly), mountSource(mountSource)
   {
   }

   static core::Error fromJson(const core::json::Object& json, Mount* pOut);

   core::json::Object toJson() const;

   std::string mountPath;
   std::string name;
   bool readOnly;
   MountSource mountSource;
};

struct JobConfig
{
   JobConfig(const std::string& name = std::string(),
             const std::string& valueType = std::string(),
             const std::string& value = std::string()) :
       name(name), valueType(valueType), value(value)
   {
   }

   static core::Error fromJson(const core::json::Object& json, JobConfig* pOut);

   core::json::Object toJson(const bool debug = false) const;

   std::string name;
   std::string valueType;
   std::string value;
};

struct ResourceLimit
{
   ResourceLimit() {}

   ResourceLimit(const std::string& limitType, const std::string& value) : type(limitType), value(value) {}

   ResourceLimit(const std::string& limitType, const std::string& maxValue, const std::string& defaultValue) :
       type(limitType), maxValue(maxValue), defaultValue(defaultValue)
   {
   }

   static core::Error fromJson(const core::json::Object& json, ResourceLimit* pOut);

   core::json::Object toJson() const;

   std::string type;

   // used for submitting/displaying job info to indicate
   // how much of a limit the job should have
   std::string value;

   // used for /info and /cluster to indicate what is permissible
   // when submitting a job
   std::string maxValue;
   std::string defaultValue;

   struct Type
   {
      static constexpr const char* CpuCount = "cpuCount";
      static constexpr const char* CpuTime = "cpuTime";
      static constexpr const char* Memory = "memory";
      static constexpr const char* MemorySwap = "memorySwap";
   };
};

struct Container
{
   static core::Error fromJson(const core::json::Object& json, Container* pOut);

   core::json::Object toJson() const;

   std::string image;
   boost::optional<int> runAsUserId;
   boost::optional<int> runAsGroupId;
   std::vector<int> supplementalGroupIds;
};

struct InitContainer
{
   static core::Error fromJson(const core::json::Object& json, InitContainer* pOut);

   core::json::Object toJson() const;

   std::string name;
   std::string image;
   std::string command;
   std::string exe;
   std::vector<std::string> args;
   std::vector<Mount> mounts;
   std::vector<std::pair<std::string, std::string>> environment;
};

struct PlacementConstraint
{
   PlacementConstraint() {}

   PlacementConstraint(const std::string& name) : name(name) {}

   PlacementConstraint(const std::string& name, const std::string& value) : name(name), value(value) {}

   static core::Error fromJson(const core::json::Object& json, PlacementConstraint* pConstraint);

   static core::Error arrayFromStr(const std::string& placementStr, std::vector<PlacementConstraint>* pConstraints);

   core::json::Object toJson() const;

   bool operator<(const PlacementConstraint& other) const
   {
      if (name == other.name)
         return value < other.value;

      return name < other.name;
   }

   std::string name;
   std::string value;
};

struct Job;
typedef boost::shared_ptr<Job> JobPtr;

struct Job
{
public:
   Job() {}

   static core::Error fromJson(const core::json::Object& jobJson, JobPtr* pOut, bool validate = true);

   core::json::Object toJson(const bool debug = false) const;
   boost::unique_lock<boost::mutex> lock();

   std::string id;
   std::string cluster;
   std::string name;
   std::string user;
   std::string group;
   std::vector<std::string> queues;
   std::string workingDirectory;
   boost::optional<Container> container;
   std::vector<InitContainer> initContainers;
   std::string host;
   std::vector<PlacementConstraint> placementConstraints;
   std::vector<ExposedPort> exposedPorts;
   std::vector<Mount> mounts;
   std::vector<JobConfig> config;
   std::vector<ResourceLimit> resourceLimits;
   std::string status;
   std::string statusMessage;
   std::string statusCode;
   boost::optional<pid_t> pid;
   boost::optional<int> exitCode;
   std::string command;
   std::string exe;
   std::vector<std::string> args;
   std::string stdin;
   std::vector<std::string> tags;
   std::vector<std::pair<std::string, std::string>> environment;
   std::string stdoutFile;
   std::string stderrFile;
   boost::posix_time::ptime lastUpdateTime;
   boost::posix_time::ptime submissionTime;

   // misc data - not intended to be serialized/deserialized
   // used to store ancillary information with the job
   std::map<std::string, boost::any> miscData;

   // user specified metadata that can be used to store arbitrary structured JSON data
   core::json::Object metadata;

   // the resource profile, if any -- the default is always "custom"
   std::string resourceProfile;

   // persistent identifier for the Launcher instance, if any
   std::string instanceId;

   bool matchesTags(const std::vector<std::string>& tags);
   bool hasTag(const std::string& tags) const;
   bool getJobConfig(const std::string& configOption, std::string* pValue);
   bool userCanAccess(const std::string& username);

   /*
   * @brief If the job is a session, returns the editor name
   */
   boost::optional<std::string> getEditor() const;

   struct Status
   {
      static constexpr const char* Pending = "Pending";
      static constexpr const char* Running = "Running";
      static constexpr const char* Suspended = "Suspended";
      static constexpr const char* Failed = "Failed";
      static constexpr const char* Finished = "Finished";
      static constexpr const char* Killed = "Killed";
      static constexpr const char* Canceled = "Canceled";

      static bool isTerminal(const std::string& status)
      {
         return status == Failed || status == Finished || status == Killed || status == Canceled;
      }
   };

private:
   boost::mutex mutex_;
};

} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
