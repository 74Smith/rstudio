/*
 * Api.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <boost/algorithm/hex.hpp>
#include <boost/asio.hpp>

#include <core/Algorithm.hpp>
#include <core/DateTime.hpp>
#include <core/http/URL.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/StringUtils.hpp>
#include <core/system/Crypto.hpp>

#include <spawner/Util.hpp>

#include "Api.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace kubernetes {

using namespace core;
using namespace plugins;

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

private:
   json::Object& volume_;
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

Error hexDecode(const std::string& str, std::string* pStr)
{
   try
   {
      *pStr = boost::algorithm::unhex(str);
      return Success();
   }
   catch (boost::algorithm::hex_decode_error& err)
   {
      return systemError(boost::system::errc::protocol_error,
                         "Could not hex decode string " + str + " - " + err.what(),
                         ERROR_LOCATION);
   }
}

std::string generateId()
{
   // generate random bytes
   std::vector<unsigned char> random;
   core::system::crypto::random(16, &random);

   // turn them into a base64 encoded string
   std::string id;
   core::system::crypto::base64Encode(random, &id);

   // convert the base64 string into hex encoding
   return hexEncode(id);
}

Error decodeId(const std::string& encodedId, std::string* pStr)
{
   // hex-decode the string into its original base64 string
   std::string base64;
   Error error = hexDecode(encodedId, &base64);
   if (error)
      return error;

   // base64 decode the base64 string
   std::vector<unsigned char> decoded;
   error = core::system::crypto::base64Decode(base64, &decoded);
   if (error)
      return error;

   *pStr = std::string(decoded.begin(), decoded.end());
   return Success();
}

void jobToKubernetesJobObject(JobPtr pJob, json::Object* pKubernetesJobObj)
{
   // jobs are keyed by name in kubernetes
   // in the spawner, jobs are keyed by a unique id
   // simply pass the unique id as the job name to kubernetes
   std::string jobName = generateId();
   pJob->id = jobName;

   json::Object& kubeJob = *pKubernetesJobObj;
   kubeJob["apiVersion"] = "batch/v1";
   kubeJob["kind"] = "Job";

   json::Object jobMetadata;
   jobMetadata["name"] = jobName;
   kubeJob["metadata"] = jobMetadata;

   json::Object jobSpec;
   jobSpec["backoffLimit"] = 1; // do not rerun failed jobs

   json::Object jobTemplate;
   json::Object jobTemplateMetadata;

   // build job labels
   json::Object jobLabels;
   const std::vector<std::string>& tags = pJob->tags;
   for (size_t i = 0; i < tags.size(); ++i)
   {
      std::string tagName = "USER_TAG_" + safe_convert::numberToString(i);
      jobLabels[tagName] = hexEncode(tags.at(i));
   }
   jobLabels["user"] = hexEncode(pJob->user);
   jobLabels["name"] = hexEncode(pJob->name);

   jobTemplateMetadata["labels"] = jobLabels;
   jobTemplateMetadata["name"] = jobName;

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

      volume["name"] = volumeMount["name"];
      boost::apply_visitor(MountVisitor(volume), mount.mount);

      volumes.push_back(volume);
      volumeMounts.push_back(volumeMount);
   }

   jobTemplateSpec["volumes"] = volumes;

   // build container
   json::Array containers;
   json::Object container;
   container["name"] = jobName + "-container";
   container["image"] = pJob->containerImage;

   bool shellCommand = !pJob->command.empty();
   std::string command = shellCommand ? pJob->command : pJob->exe;
   if (!command.empty())
   {
      json::Array commandArray;

      if (shellCommand)
      {
         // shell command - wrap in /bin/sh
         commandArray.push_back("/bin/sh");
      }
      else
      {
         // exe - simply forward it as it was received
         commandArray.push_back(command);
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
      argsArray.push_back("-c");

      std::string shellCommand = command;
      std::string commandArgs = boost::algorithm::join(jobArgs, " ");
      if (!commandArgs.empty())
         shellCommand += " " + commandArgs;

      argsArray.push_back(shellCommand);
   }
   else
   {
      // exe - forward args as is
      for (const std::string& arg : jobArgs)
         argsArray.push_back(arg);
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

   // build container ports
   const std::vector<ExposedPort>& exposedPorts = pJob->exposedPorts;
   json::Array portsArray;
   for (const ExposedPort& port : exposedPorts)
   {
      json::Object portObj;
      portObj["containerPort"] = port.targetPort;
      portObj["hostPort"] = port.publishedPort;
      portsArray.push_back(portObj);
   }
   container["ports"] = portsArray;

   // build container resource limits
   const std::vector<ResourceLimit>& resourceLimits = pJob->resourceLimits;
   json::Object resources;
   json::Object limits;
   for (const ResourceLimit& limit : resourceLimits)
   {
      if (limit.type == ResourceLimit::Type::CpuCount)
      {
         limits["cpu"] = limit.value;
      }
      else if (limit.type == ResourceLimit::Type::Memory)
      {
         limits["memory"] = limit.value;
      }
   }
   resources["limits"] = limits;
   container["resources"] = resources;

   container["volumeMounts"] = volumeMounts;
   containers.push_back(container);
   jobTemplateSpec["containers"] = containers;

   jobTemplate["spec"] = jobTemplateSpec;
   jobSpec["template"] = jobTemplate;
   kubeJob["spec"] = jobSpec;

   util::debugLog([=](){ return "Constructed kubernetes job: " + json::write(kubeJob); });
}

} // anonymous namespace

Api::Api(const std::string& apiUrl,
         const std::string& authToken,
         const FilePath& scratchPath,
         const boost::posix_time::time_duration& jobExpirationTime,
         const boost::posix_time::time_duration& jobPruneCheckTime,
         boost::shared_ptr<IFrameworkCommunicator> comms) :
   ApiBase(comms),
   apiUrl_(apiUrl),
   authToken_(authToken),
   jobExpirationTime_(jobExpirationTime),
   jobPruneCheckTime_(jobPruneCheckTime), comms_(comms)
{
}

Error Api::init()
{
   Error error = ApiBase::init();
   if (error)
      return error;

   error = parseUrl();
   if (error)
      return error;

   restartPruneTimer();

   return Success();
}

void Api::restartPruneTimer()
{
   pruneTimer_.reset(new boost::asio::deadline_timer(comms_->ioService(),
                                                     jobPruneCheckTime_));
   pruneTimer_->async_wait(boost::bind(&Api::onPruneTimerCallback, boost::weak_ptr<Api>(shared_from_this()),
                                       boost::asio::placeholders::error));
}

void Api::onPruneTimerCallback(const boost::weak_ptr<Api>& instance, const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   // attempt to upgrade the weak pointer to a shared pointer
   // if that fails, the instance that requested the callback has been freed, so do nothing
   if (boost::shared_ptr<Api> impl = instance.lock())
   {
      impl->onPruneTimer();
   }
}

void Api::onPruneTimer()
{
   pruneExpiredJobs();
   restartPruneTimer();
}

void Api::pruneExpiredJobs()
{
}

Error Api::parseUrl()
{
   http::URL url(apiUrl_);
   if (!url.isValid())
      return systemError(boost::system::errc::invalid_argument, "Invalid Kubernetes URL", ERROR_LOCATION);

   protocol_ = url.protocol();
   host_ = url.hostname();
   port_ = url.portStr();
   apiBaseUri_ = url.path();

   return Success();
}

std::string Api::createApiUri(const std::string& relativeUri)
{
   http::URL url(http::URL::complete(apiUrl_, relativeUri));

   if (!url.isValid())
      return relativeUri;

   return url.path();
}

boost::shared_ptr<http::IAsyncClient> Api::createKubernetesClient()
{
   boost::shared_ptr<http::IAsyncClient> pClient;

   if (protocol_ == "https")
   {
      pClient = boost::make_shared<http::TcpIpAsyncClientSsl>(comms_->ioService(), host_, port_, true);
   }
   else
   {
      pClient = boost::make_shared<http::TcpIpAsyncClient>(comms_->ioService(), host_, port_);
   }

   pClient->request().setHeader("Content-Type", "application/json");
   pClient->request().setHeader("Authorization", "Bearer " + authToken_);
   pClient->request().setHost(host_ + ":" + port_);

   return pClient;
}

void Api::getClusterInfo(uint64_t requestId)
{
   json::Array configParams;
   json::Array resourceLimits;
   ResourceLimit cpuLimit(ResourceLimit::Type::CpuCount);
   ResourceLimit memoryLimit(ResourceLimit::Type::Memory);
   resourceLimits.push_back(cpuLimit.toJson());
   resourceLimits.push_back(memoryLimit.toJson());

   ClusterInfoResponse response(requestId, nextResponseId(), true, json::Array(),
                                configParams, resourceLimits);
   comms_->sendResponse(response);
}

void Api::submitJob(uint64_t requestId, JobPtr pJob)
{
   // perform additional job validation specific to kubernetes
   if (pJob->containerImage.empty())
   {
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::InvalidRequest,
                                         "containerImage required"));
      return;
   }

   // translate the incoming job request to a kubernetes job object
   json::Object kubernetesJob;
   jobToKubernetesJobObject(pJob, &kubernetesJob);

   // post job to kubernetes api
   boost::shared_ptr<http::IAsyncClient> pClient = createKubernetesClient();
   pClient->request().setMethod("POST");
   pClient->request().setBody(json::write(kubernetesJob));
   pClient->request().setUri(createApiUri("apis/batch/v1/namespaces/rstudio/jobs"));
   pClient->execute(
    [=](const http::Response& response)
    {
       util::debugLog([&](){ return "Received post job response: " +
                             response.statusMessage() + " - " + response.body(); });

       if (response.statusCode() != http::status::Created)
       {
          comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                             ResponseError::UnknownError,
                                             "Kubernetes API failure"));
          return;
       }

       // send the current job status back to the client
       pJob->status = Job::Status::Pending;
       json::Object outJobJson = pJob->toJson();
       comms_->sendResponse(JobStateResponse(requestId, nextResponseId(), outJobJson));
    },
    [=](const Error& error)
    {
       LOG_ERROR(error);
       comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                          ResponseError::UnknownError,
                                          "Kubernetes API failure"));
    });
}

} // namespace kubernetes
} // namespace impls
} // namespace spawner
} // namespace rstudio
