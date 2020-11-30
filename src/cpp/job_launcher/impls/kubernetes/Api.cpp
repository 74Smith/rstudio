/*
 * Api.cpp
 *
 * Copyright (C) 2020 by RStudio, PBC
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

#include "Api.hpp"

#include <boost/asio.hpp>

#include <core/Algorithm.hpp>
#include <core/DateTime.hpp>
#include <core/http/URL.hpp>
#include <core/json/JsonRpc.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/StringUtils.hpp>

#include <launcher/Util.hpp>

#include "KubernetesObjectHelpers.hpp"
#include "KubernetesOutputStream.hpp"
#include "KubernetesResourceUtilizationStream.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

using namespace core;
using namespace plugins;

namespace {

std::string placementConstraintsStr(const std::set<PlacementConstraint>& constraints)
{
   std::string result;
   for (const PlacementConstraint& constraint : constraints)
   {
      result += constraint.name;
      if (!constraint.value.empty())
         result += (":" + constraint.value);
      result += ",";
   }

   boost::trim_right_if(result, boost::is_any_of(","));
   return result;
}

std::vector<ExposedPort> getServicePorts(const std::vector<ExposedPort>& exposedPorts)
{
   std::vector<ExposedPort> servicePorts;
   for (const ExposedPort& exposedPort : exposedPorts)
   {
      if (!exposedPort.publishedPort)
      {
         // this port should be randomly generated, thus needs a kubernetes service
         servicePorts.push_back(exposedPort);
      }
   }
   return servicePorts;
}

void onJobServiceCreated(const json::Object& response,
                         JobPtr& pJob)
{
   // update job service port numbers with service data returned from kubernetes
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();
   Error error = fillJobWithKubernetesServiceData(pJob, response);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   util::debugLog([&]() { return "Successfully created service for job: " + pJob->id; });
}

void onJobServiceCreationError(const Error& error,
                               const std::string& id)
{
   LOG_ERROR_MESSAGE("Could not create kubernetes service for job: " + id);
   LOG_ERROR(error);
}

void onJobStdinWritten(const std::string& id)
{
   util::debugLog([&]() { return "Wrote stdin to job: " + id; });
}

void onJobStdinWriteError(const Error& error,
                          const std::string& id)
{
   LOG_ERROR_MESSAGE("Could not write stdin for job: " + id);
   LOG_ERROR(error);
}

} // anonymous namespace

Api::Api(const std::string& apiUrl,
         const std::string& authToken,
         const std::string& kubernetesNamespace,
         bool verifySslCerts,
         const std::string& certificateAuthority,
         unsigned int fetchLimit,
         unsigned int watchTimeoutSeconds,
         const boost::posix_time::time_duration& jobExpirationTime,
         const boost::posix_time::time_duration& jobPruneCheckTime,
         const boost::shared_ptr<UserProfiles>& pProfiles,
         boost::shared_ptr<IFrameworkCommunicator> comms) :
   ApiBase(comms),
   kubernetesApi_(new KubernetesApi(comms->ioService(), apiUrl, authToken,
                                    kubernetesNamespace, verifySslCerts, certificateAuthority, fetchLimit)),
   watchTimeoutSeconds_(watchTimeoutSeconds),
   jobExpirationTime_(jobExpirationTime),
   jobPruneCheckTime_(jobPruneCheckTime),
   userProfiles_(pProfiles),
   comms_(comms)
{
}

Error Api::init()
{
   Error error = ApiBase::init();
   if (error)
      return error;

   // initialize kubernetes api
   error = kubernetesApi_->initialize();
   if (error)
      return error;

   // initialize job pruner
   boost::weak_ptr<Api> weak(boost::static_pointer_cast<Api>(shared_from_this()));
   jobPruner_.reset(
      new JobPruner(comms_->ioService(),
                    jobRepository(),
                    jobExpirationTime_,
                    jobPruneCheckTime_,
                    [weak](const JobPtr& pJob,
                               const DeleteHandler& onDelete,
                               const http::ErrorHandler& onError)
                    {
                        if (SharedThis instance = weak.lock())
                           instance->kubernetesApi_->fullyDeleteJob(pJob->id, onDelete, onError);
                    }));

   // bootstrap jobs - pull kubernetes jobs into memory for quick caching
   error = bootstrap();
   if (error)
      return error;

   // create kubernetes job status watcher to monitor for job updates
   // coming from the kubernetes api
   kubernetesJobStatusWatcher_.reset(
            new KubernetesJobStatusWatcher(jobRepository(),
                                           kubernetesApi_,
                                           notifier_,
                                           jobPruner_,
                                           watchTimeoutSeconds_));
   error = kubernetesJobStatusWatcher_->initialize();
   if (error)
      return error;

   // start job pruner
   jobPruner_->restartPruneTimer();

   return Success();
}

JobRepositoryPtr Api::createJobRepository()
{
   // initialize job repository
   return JobRepositoryPtr(new KubernetesJobRepository());
}

KubernetesJobRepositoryPtr Api::jobRepository() const
{
   return boost::static_pointer_cast<KubernetesJobRepository>(jobRepository_);
}

JobStatusNotifierPtr Api::createJobStatusNotifier()
{
   // create job status notifier with no persistence
   // no job state is cached to disk since Kubernetes API is the source of truth
   return boost::make_shared<JobStatusNotifier>();
}

Error Api::bootstrap()
{
   // synchronously pull down vital state from kubernetes
   // we do this synchronously because we want to prevent
   // additional initialization if this fails

   Error error = Success();

   kubernetesApi_->getJobsSync(
    [&](const json::Array& jobs)
    {
      for (const json::Value& val : jobs)
      {
         const json::Object& job = val.getObject();

         JobPtr pJob;
         Error err = kubernetesJobObjectToJob(job, &pJob);
         if (err)
         {
            // if we cannot parse the kubernetes job, simply log the error
            // if we returned failure for this, an externally placed job that is malformed
            // by our standards could prevent us from starting
            LOG_ERROR(err);
            continue;
         }

         jobRepository()->insertJob(pJob);
      }
    },
    [&](const Error& err)
    {
       error = err;
    });

   if (error)
      return error;

   kubernetesApi_->getPodsSync(
    [&](const json::Array& pods)
    {
       // map pods to jobs
       for (const json::Value& pod : pods)
       {
          const json::Object& podObject = pod.getObject();

          std::string podName;
          Error err = getPodNameFromPodObject(podObject, &podName);
          if (err)
          {
             LOG_ERROR(err);
             continue;
          }

          // determine which job this pod belongs to
          std::string jobName;
          err = getJobNameFromKubernetesObject(podObject, &jobName);
          if (err)
          {
             LOG_ERROR(err);
             continue;
          }

          // associate the pod with its job
          JobPtr pJob = jobRepository()->getJobById(jobName, "*");
          if (pJob)
             jobRepository()->addJobPod(pJob->lock(), pJob, podName);
       }
    },
    [&](const Error& err)
    {
       error = err;
    });

   if (error)
      return error;

   std::set<std::string> jobsWithServices;
   kubernetesApi_->getServicesSync(
    [&](const json::Array& services)
    {
       for (const json::Value& service : services)
       {
          const json::Object& serviceObject = service.getObject();

          // determine which job this service belongs to
          std::string jobName;
          Error err = getJobNameFromKubernetesObject(serviceObject, &jobName);
          if (err)
          {
             LOG_ERROR(err);
             continue;
          }

          JobPtr pJob = jobRepository()->getJobById(jobName, "*");
          if (pJob)
          {
             // fill in any details from exposed service for the job (if any)
             Error err = fillJobWithKubernetesServiceData(pJob, serviceObject);
             if (err)
             {
                LOG_ERROR(err);
                continue;
             }

             // mark this job as having a service associated with it
             jobsWithServices.insert(pJob->id);
          }
       }
    },
    [&](const Error& err)
    {
       error = err;
    });

   if (error)
      return error;

   for (const JobPtr& pJob : jobRepository()->jobs("*"))
   {
      // check to see if we need to create a service for this job
      // it is possible it was not created before the plugin was restarted
      std::vector<ExposedPort> servicePorts = getServicePorts(pJob->exposedPorts);
      bool needsService = jobsWithServices.count(pJob->id) == 0 && !servicePorts.empty();

      // check if stdin should be written for the job
      // we have no way to determine if we already wrote stdin, but it can only be written once
      // therefore, it's safe to just go ahead and attempt to write it again
      bool needsStdin = !pJob->stdin.empty();

      if (!needsService && !needsStdin)
         continue;

      SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());

      auto writeStdin = [=](const JobPtr& pJob)
      {
         if (needsStdin)
         {
            instance->kubernetesApi_->writeStdinToJob(pJob->id,
                                                      pJob->stdin,
                                                      boost::bind(onJobStdinWritten, pJob->id),
                                                      boost::bind(onJobStdinWriteError, _1, pJob->id));
         }
      };

      auto createService = [=](const JobPtr& pJob)
      {
         if (needsService)
         {
            json::Object kubernetesService;
            jobToKubernetesServiceObject(pJob, &kubernetesService);

            instance->kubernetesApi_->createService(kubernetesService,
                                                    boost::bind(onJobServiceCreated, _1, pJob),
                                                    boost::bind(onJobServiceCreationError, _1, pJob->id));
         }
      };

      if (pJob->status == Job::Status::Pending)
      {
         // job has not started yet, but we'll need to create a service or write stdin when it does
         // start a status watcher to handle it
         std::string subscriptionKey = "BOOTSTRAP." + pJob->id;
         JobStatusNotifier::SubscriptionHandle subscription = notifier_->subscribeToJob(pJob->id,
          [=](JobPtr pUpdatedJob)
          {
             boost::unique_lock<boost::mutex> jobLock = pUpdatedJob->lock();

             if (pUpdatedJob->status == Job::Status::Running)
             {
                writeStdin(pUpdatedJob);
                createService(pUpdatedJob);
             }

             if (pJob->status != Job::Status::Pending)
             {
                // stop listening to the job subscription as we no longer care about its status updates
                instance->removeJobSubscriptionHandle(subscriptionKey);
             }
          });

         // save the subscription handle to keep it alive
         saveJobSubscriptionHandle(subscriptionKey, subscription);
      }
      else if (pJob->status == Job::Status::Running)
      {
         // job is running and is supposed to have a running service or stdin but doesn't
         // this is likely because this plugin was not running when the job transitioned
         // to the running state - we need to explicitly handle this now
         writeStdin(pJob);
         createService(pJob);
      }
   }

   // prune any jobs that may have expired while the program was not running
   jobPruner_->pruneExpiredJobs();

   return error;
}

void Api::saveJobSubscriptionHandle(const std::string& key,
                                    const JobStatusNotifier::SubscriptionHandle& subscription)
{
   boost::unique_lock<boost::mutex> lock(subscriptionMutex_);
   subscriptionHandles_[key] = subscription;
}

void Api::removeJobSubscriptionHandle(const std::string& key)
{
   boost::unique_lock<boost::mutex> lock(subscriptionMutex_);
   subscriptionHandles_.erase(key);
}

void Api::getClusterInfo(const boost::shared_ptr<ClusterInfoRequest>& request)
{
   uint64_t requestId = request->requestId;
   std::string username = request->requestUsername;

   core::system::User userObj;
   if (!getUser(requestId, username, &userObj))
      return;

   json::Array resourceLimits;

   double cpuLimit = userProfiles_->cpuLimit(userObj);
   std::string cpuLimitStr, cpuDefaultStr;
   if (cpuLimit != 0.0)
      cpuLimitStr = safe_convert::numberToString(cpuLimit);
   double defaultCpuLimit = userProfiles_->defaultCpu(userObj);
   if (defaultCpuLimit != 0.0)
      cpuDefaultStr = safe_convert::numberToString(defaultCpuLimit);
   ResourceLimit cpuResourceLimit(ResourceLimit::Type::CpuCount, cpuLimitStr, cpuDefaultStr);
   resourceLimits.push_back(cpuResourceLimit.toJson());

   double memoryLimit = userProfiles_->memoryLimit(userObj);
   std::string memoryLimitStr, memoryDefaultStr;
   if (memoryLimit != 0.0)
      memoryLimitStr = safe_convert::numberToString(memoryLimit);
   double defaultMemoryLimit = userProfiles_->defaultMemory(userObj);
   if (defaultMemoryLimit != 0.0)
      memoryDefaultStr = safe_convert::numberToString(defaultMemoryLimit);
   ResourceLimit memoryResourceLimit(ResourceLimit::Type::Memory, memoryLimitStr, memoryDefaultStr);
   resourceLimits.push_back(memoryResourceLimit.toJson());

   // only expose GPUs if some are specified in the profiles
   // this is an optional beta feature of Kubernetes as of 1.10
   double nvidiaGpuLimit = userProfiles_->nvidiaGpuLimit(userObj);
   if (nvidiaGpuLimit != 0.0)
   {
      double defaultNvidiaGpuLimit = userProfiles_->defaultNvidiaGpu(userObj);
      std::string gpuLimitStr = safe_convert::numberToString(nvidiaGpuLimit);
      std::string gpuDefaultStr = safe_convert::numberToString(defaultNvidiaGpuLimit);
      ResourceLimit gpuResourceLimit(kNvidiaGpuResourceType, gpuLimitStr, gpuDefaultStr);
      resourceLimits.push_back(gpuResourceLimit.toJson());
   }

   double amdGpuLimit = userProfiles_->amdGpuLimit(userObj);
   if (amdGpuLimit != 0.0)
   {
      double defaultAmdGpuLimit = userProfiles_->defaultAmdGpu(userObj);
      std::string gpuLimitStr = safe_convert::numberToString(amdGpuLimit);
      std::string gpuDefaultStr = safe_convert::numberToString(defaultAmdGpuLimit);
      ResourceLimit gpuResourceLimit(kAmdGpuResourceType, gpuLimitStr, gpuDefaultStr);
      resourceLimits.push_back(gpuResourceLimit.toJson());
   }

   std::string defaultImage = userProfiles_->defaultContainerImage(userObj);
   bool allowUnknownImages = userProfiles_->allowUnknownImages(userObj);

   std::set<PlacementConstraint> placementConstraints= userProfiles_->placementConstraints(userObj);
   json::Array placementConstraintsArray;
   for (const PlacementConstraint& constraint : placementConstraints)
   {
      json::Object constraintObj = constraint.toJson();
      placementConstraintsArray.push_back(constraintObj);
   }

   std::set<std::string> containerImages = userProfiles_->containerImages(userObj);
   json::Array containerImagesArray;
   for (const std::string& image : containerImages)
   {
      containerImagesArray.push_back(json::Value(image));
   }

   json::Array configParams;
   configParams.push_back(JobConfig("secret", "string").toJson());

   ClusterInfoResponse response(requestId, nextResponseId(), true, json::Array(),
                                configParams, resourceLimits, containerImagesArray,
                                defaultImage, allowUnknownImages, placementConstraintsArray);
   comms_->sendResponse(response);
}

void Api::submitJob(const boost::shared_ptr<SubmitJobRequest>& request,
                    JobPtr pJob)
{
   uint64_t requestId = request->requestId;
   std::string username = pJob->user;

   core::system::User userObj;
   if (!getUser(requestId, username, &userObj))
      return;

   if (!pJob->container || pJob->container.get().image.empty())
   {
      // no container image specified - stamp the default if there is one
      // if not, error out since we cannot start a job without a container image
      std::string defaultImage = userProfiles_->defaultContainerImage(userObj);
      if (!defaultImage.empty())
      {
         if (!pJob->container)
         {
            Container container;
            container.image = defaultImage;
            pJob->container = container;
         }
         else
         {
            pJob->container.get().image = defaultImage;
         }
      }
      else
      {
         comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                            ResponseError::InvalidRequest,
                                            "container required"));
         return;
      }
   }

   // check user profiles to ensure that the user has selected a valid image
   bool allowUnknownImages = userProfiles_->allowUnknownImages(userObj);
   if (!allowUnknownImages)
   {
      std::set<std::string> allowedImages = userProfiles_->containerImages(userObj);
      if (allowedImages.count(pJob->container.get().image) == 0)
      {
         comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                            ResponseError::InvalidRequest,
                                            "container.image must be one of " + boost::join(allowedImages, ",")));
         return;
      }
   }

   // check to ensure chosen placement constraints are allowed
   std::set<PlacementConstraint> allowedConstraints = userProfiles_->placementConstraints(userObj);
   for (const PlacementConstraint& constraint : pJob->placementConstraints)
   {
      // key and value match exactly
      if (allowedConstraints.count(constraint) != 0)
         continue;

      // configured constraints that have no value specified allow the user to enter any value
      bool match = false;
      for (const PlacementConstraint& allowedConstraint : allowedConstraints)
      {
         if (allowedConstraint.value.empty() && allowedConstraint.name == constraint.name)
         {
            match = true;
            break;
         }
      }

      if (!match)
      {
         comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                            ResponseError::InvalidRequest,
                                            "Invalid placementConstraint value: " +
                                               constraint.name + ":" + constraint.value + " - must be one of " +
                                               placementConstraintsStr(allowedConstraints)));
         return;
      }
   }

   // validate any specified secrets
   for (const JobConfig& config : pJob->config)
   {
      if (config.name == "secret")
      {
         std::string packedSecret = config.value;

         std::vector<std::string> unpackedSecret;
         boost::split(unpackedSecret, packedSecret, boost::is_any_of(":"));

         if (unpackedSecret.size() != 3)
         {
            comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                               ResponseError::InvalidRequest,
                                               "Invalid secret: " + packedSecret + " - must be in the form "
                                               "of [Secret name]:[Secret key]:[Environment var name]"));
            return;
         }
      }
   }

   bool cpuLimitSpecified = false;
   bool memoryLimitSpecified = false;
   bool nvidiaGpuLimitSpecified = false;
   bool amdGpuLimitSpecified = false;

   double cpuLimit = userProfiles_->cpuLimit(userObj);
   double memoryLimit = userProfiles_->memoryLimit(userObj);
   int nvidiaGpuLimit = userProfiles_->nvidiaGpuLimit(userObj);
   int amdGpuLimit = userProfiles_->amdGpuLimit(userObj);

   auto checkGpuLimit = [&](const ResourceLimit& limit, int maxValue)
   {
      boost::optional<int> limitVal = safe_convert::stringTo<int>(limit.value);
      if (!limitVal.has_value())
      {
         comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                            ResponseError::InvalidRequest,
                                            "Specified " + limit.type + " must be a positive whole number"));
         return false;
      }
      else if (limitVal.get() > maxValue)
      {
         comms_->sendResponse(
                  ErrorResponse(requestId, nextResponseId(),
                                ResponseError::InvalidRequest,
                                "Specified " + limit.type + " must be a positive whole number which is less than or equal to " +
                                   safe_convert::numberToString(maxValue)));
         return false;
      }

      return true;
   };

   // check to ensure requested limits are within permissable range
   for (const ResourceLimit& limit : pJob->resourceLimits)
   {
      if (limit.type == ResourceLimit::Type::CpuCount)
      {
         if (!validateLimit(requestId, cpuLimit, limit.value, "CPU"))
            return;

         cpuLimitSpecified = true;
      }
      else if (limit.type == ResourceLimit::Type::Memory)
      {
         if (!validateLimit(requestId, memoryLimit, limit.value, "Memory"))
            return;

         memoryLimitSpecified = true;
      }
      else if (limit.type == kNvidiaGpuResourceType)
      {
         if (!validateLimit(requestId,
                            nvidiaGpuLimit,
                            limit.value,
                            kNvidiaGpuResourceType,
                            true /** allow zero **/))
            return;

         nvidiaGpuLimitSpecified = true;
      }
      else if (limit.type == kAmdGpuResourceType)
      {
         if (!validateLimit(requestId,
                            amdGpuLimit,
                            limit.value,
                            kAmdGpuResourceType,
                            true /** allow zero **/))
            return;

         amdGpuLimitSpecified = true;
      }
   }

   // stamp default limits if none were specified
   if (!cpuLimitSpecified)
   {
      double defaultCpu = userProfiles_->defaultCpu(userObj);
      if (defaultCpu != 0.0)
      {
         pJob->resourceLimits.emplace_back(ResourceLimit::Type::CpuCount,
                                           safe_convert::numberToString(defaultCpu));
      }
   }

   if (!memoryLimitSpecified)
   {
      double defaultMemory = userProfiles_->defaultMemory(userObj);
      if (defaultMemory != 0.0)
      {
         pJob->resourceLimits.emplace_back(ResourceLimit::Type::Memory,
                                           safe_convert::numberToString(defaultMemory));
      }
   }

   if (!nvidiaGpuLimitSpecified)
   {
      int defaultGpu = userProfiles_->defaultNvidiaGpu(userObj);
      if (defaultGpu != 0)
      {
         pJob->resourceLimits.emplace_back(kNvidiaGpuResourceType,
                                           safe_convert::numberToString(defaultGpu));
      }
   }

   if (!amdGpuLimitSpecified)
   {
      int defaultGpu = userProfiles_->defaultAmdGpu(userObj);
      if (defaultGpu != 0)
      {
         pJob->resourceLimits.emplace_back(kAmdGpuResourceType,
                                           safe_convert::numberToString(defaultGpu));
      }
   }

   double cpuRequestRatio = userProfiles_->cpuRequestRatio(userObj);
   double memoryRequestRatio = userProfiles_->memoryRequestRatio(userObj);

   // set submission time of the job
   // this will eventually be overwritten by when Kubernetes received it
   // but we stamp this here so we have an initial value
   pJob->submissionTime = boost::posix_time::microsec_clock::universal_time();

   // translate the incoming job request to a kubernetes job object
   json::Object kubernetesJob;
   Error error = jobToKubernetesJobObject(pJob, cpuRequestRatio, memoryRequestRatio, &kubernetesJob);
   if (error)
   {
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::InvalidRequest,
                                         error.getProperty("description")));
      return;
   }

   // apply user-specified job JSON overrides (if applicable)
   std::vector<std::pair<std::string, json::Value>> jobOverrides =
         userProfiles_->jobJsonOverrides(userObj);
   for (const std::pair<std::string, json::Value>& override : jobOverrides)
   {
      LOG_DEBUG_MESSAGE("Applying job json override: " + override.first);
      Error error = kubernetesJob.setValueAtPointerPath(override.first, override.second);
      if (error)
      {
         LOG_ERROR(error);
      }
   }

   // post job to kubernetes api
   SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());
   kubernetesApi_->createJob(kubernetesJob,
    [=](const json::Object& response)
    {       
       boost::unique_lock<boost::mutex> jobLock = pJob->lock();

       // get important info from returned Kubernetes job object
       std::string uid;
       boost::posix_time::ptime creationTime;
       Error error = infoFromKubernetesJobResponse(response, &pJob->id, &uid, &creationTime);
       if (error)
       {
          instance->comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                                       ResponseError::UnknownError,
                                                       "Kubernetes did not return proper job object"));
          return;
       }

       pJob->miscData[kKubernetesUid] = uid;

       // update job status for the newly created job
       // we use the creation time from Kubernetes' point-of-view
       // to prevent issues with clock skew
       instance->notifier_->updateJobStatus(jobLock, pJob, Job::Status::Pending, std::string(), creationTime);
       instance->jobRepository_->insertJob(pJob);

       // send the current job status back to the client
       json::Object outJobJson = pJob->toJson();
       instance->comms_->sendResponse(JobStateResponse(requestId, nextResponseId(), outJobJson));

       // determine which ports need to be exposed via a service, if any
       std::vector<ExposedPort> servicePorts = getServicePorts(pJob->exposedPorts);

       // if we need to send stdin or expose a service, do so once the container starts
       if (pJob->stdin.empty() && servicePorts.empty())
          return;

       std::string subscriptionKey = "CREATE." + pJob->id;
       JobStatusNotifier::SubscriptionHandle subscription = instance->notifier_->subscribeToJob(pJob->id,
        [=](JobPtr pUpdatedJob)
        {
           boost::unique_lock<boost::mutex> jobLock = pUpdatedJob->lock();

           if (pUpdatedJob->status == Job::Status::Running)
           {
              if (!pUpdatedJob->stdin.empty())
              {
                 instance->kubernetesApi_->writeStdinToJob(pUpdatedJob->id,
                                                           pUpdatedJob->stdin,
                                                           boost::bind(onJobStdinWritten, pUpdatedJob->id),
                                                           boost::bind(onJobStdinWriteError, _1, pUpdatedJob->id));
              }

              if (!servicePorts.empty())
              {
                 json::Object kubernetesService;
                 jobToKubernetesServiceObject(pUpdatedJob, &kubernetesService);

                 instance->kubernetesApi_->createService(kubernetesService,
                                                         boost::bind(onJobServiceCreated, _1, pUpdatedJob),
                                                         boost::bind(onJobServiceCreationError, _1, pUpdatedJob->id));
              }
           }

           if (pJob->status != Job::Status::Pending)
           {
              // stop listening to the job subscription as we no longer care about its status updates
              instance->removeJobSubscriptionHandle(subscriptionKey);
           }
        });

       // save the subscription handle to keep it alive
       saveJobSubscriptionHandle(subscriptionKey, subscription);
    },
    [=](const Error& error)
    {
       LOG_ERROR(error);
       instance->comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                                    ResponseError::UnknownError,
                                                    "Kubernetes API failure"));
    });
}

boost::shared_ptr<ResourceUtilizationStream>
Api::createJobResourceUtilizationStream(const boost::shared_ptr<JobResourceUtilizationRequest>& request,
                                        const JobPtr& pJob)
{
   uint64_t requestId = request->requestId;
   boost::shared_ptr<ResourceUtilizationStream> stream;

   // check to make sure the job is running before attempting to create the stream
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();
   if (pJob->status != Job::Status::Running)
   {
      jobLock.unlock();

      util::debugLog([&]() { return "Not creating stream for job " + pJob->id +
                             " - job is not running"; });

      sendJobNotRunningError(requestId);

      return stream;
   }

   util::debugLog([&]() { return "Creating stream for job " + pJob->id; });

   stream.reset(new KubernetesResourceUtilizationStream(
                   pJob->id, requestId, kubernetesApi_,
                   boost::bind(&ApiBase::onResourceDataCallback,
                   boost::weak_ptr<ApiBase>(shared_from_this()),
                   requestId, pJob->id, _1, _2, _3)));

   return stream;
}

boost::shared_ptr<OutputStream>
Api::createJobOutputStream(const boost::shared_ptr<JobOutputRequest>& request,
                           const JobPtr& pJob)
{
   uint64_t requestId = request->requestId;

   boost::shared_ptr<OutputStream> stream(
            new KubernetesOutputStream(pJob->id, kubernetesApi_,
                                       boost::bind(&ApiBase::onOutputDataCallback,
                                                   boost::weak_ptr<ApiBase>(shared_from_this()),
                                                   requestId, pJob->id, _1, _2),
                                       boost::bind(&ApiBase::onOutputErrorCallback,
                                                   boost::weak_ptr<ApiBase>(shared_from_this()),
                                                   requestId, pJob->id)));
   return stream;
}

void Api::getJobNetwork(const boost::shared_ptr<JobNetworkRequest>& request,
                        const JobPtr& pJob)
{
   uint64_t requestId = request->requestId;
   SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());

   // fetch the network information for the cluster
   kubernetesApi_->getNodes(
    [instance, requestId, pJob](const json::Array& nodes)
    {
       boost::unique_lock<boost::mutex> jobLock = pJob->lock();
       std::vector<std::string> ipAddresses = getIpAddressesForNode(nodes, pJob->host);
       JobNetworkResponse response(requestId, instance->nextResponseId(), pJob->host, ipAddresses);
       instance->comms_->sendResponse(response);
    },
    [instance, requestId, pJob](const Error& error)
    {
       LOG_ERROR(error);

       // if an error occurs, we can still return the IP address that we already have for the job
       // this is indicated by the internal IP from Kubernetes which is stamped on hostIP
       boost::unique_lock<boost::mutex> jobLock = pJob->lock();
       JobNetworkResponse response(requestId, instance->nextResponseId(), pJob->host, {pJob->host});
       instance->comms_->sendResponse(response);
    });
}

void Api::controlJob(const boost::shared_ptr<JobControlRequest>& request,
                     const JobPtr& pJob)
{
   uint64_t requestId = request->requestId;
   int operation = request->operation;
   SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());

   // lock the state of the job while we attempt to change its state
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   auto onError = [=](const Error& error)
   {
      LOG_ERROR(error);
      instance->comms_->sendResponse(ErrorResponse(requestId, instance->nextResponseId(),
                                                   ResponseError::JobControlFailure,
                                                   "Failed to perform operation"));
   };

   auto onSuccess = [=]()
   {
      instance->comms_->sendResponse(JobControlResponse(requestId, instance->nextResponseId(),
                                                        "Job command completed successfully", true));
   };

   auto fetchPod = [=](const boost::function<void(const std::string&)> onPodFetched)
   {
      kubernetesApi_->getJobPods(pJob->id,
       [=](const json::Array& pods)
       {
          if (pods.getSize() == 0)
          {
             comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                                ResponseError::InvalidJobState,
                                                "Job has no running pods"));
             return;
          }

          const json::Object& pod = pods.getFront().getObject();

          std::string podName;
          Error error = getPodNameFromPodObject(pod, &podName);
          if (error)
          {
             onError(error);
             return;
          }

          onPodFetched(podName);
       }, onError);
   };

   // perform control operation if the job is in the correct state
   switch (operation)
   {
      case JobOperation::Cancel:
      {
         kubernetesApi_->fullyDeleteJob(pJob->id, onSuccess, onError);

         return;
      }
      case JobOperation::Suspend:
      {
         fetchPod(
          [=](const std::string& podName)
          {
             kubernetesApi_->execPod(podName, "kill -SIGSTOP -1",
              [=]()
              {
                 // kubernetes provides no way for us to truly know if the job is suspended
                 // use suspend/resume at your own risk
                 boost::unique_lock<boost::mutex> jobLock = pJob->lock();
                 instance->notifier_->updateJobStatus(jobLock,
                                                      pJob,
                                                      Job::Status::Suspended,
                                                      std::string(),
                                                      pJob->lastUpdateTime);
                 onSuccess();

              }, onError);
          });

         return;
      }
      case JobOperation::Resume:
      {
         fetchPod(
          [=](const std::string& podName)
          {
             kubernetesApi_->execPod(podName, "kill -SIGCONT -1",
              [=]()
              {
                 // kubernetes provides no way for us to truly know if the job is no longer suspended
                 // use suspend/resume at your own risk
                 boost::unique_lock<boost::mutex> jobLock = pJob->lock();
                 instance->notifier_->updateJobStatus(jobLock,
                                                      pJob,
                                                      Job::Status::Running,
                                                      std::string(),
                                                      pJob->lastUpdateTime);
                 onSuccess();

              }, onError);
          });

         return;
      }
      case JobOperation::Stop:
      {
         fetchPod(
          [=](const std::string& podName)
          {
             kubernetesApi_->execPod(podName, "kill -SIGTERM -1", onSuccess, onError);
          });

         return;
      }
      case JobOperation::Kill:
      {
         kubernetesApi_->fullyDeleteJob(pJob->id, onSuccess, onError);

         return;
      }
      default:
      {
         // unsupported operation
         BOOST_ASSERT(false);
         comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                            ResponseError::InvalidRequest,
                                            "Operation not supported"));
         return;
      }
   }
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
