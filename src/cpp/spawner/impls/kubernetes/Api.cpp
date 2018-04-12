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

#include <boost/asio.hpp>

#include <core/Algorithm.hpp>
#include <core/DateTime.hpp>
#include <core/http/URL.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/StringUtils.hpp>

#include <spawner/Util.hpp>

#include "Api.hpp"
#include "KubernetesObjectHelpers.hpp"
#include "KubernetesOutputStream.hpp"
#include "KubernetesResourceUtilizationStream.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace kubernetes {

using namespace core;
using namespace plugins;

namespace {

} // anonymous namespace

Api::Api(const std::string& apiUrl,
         const std::string& authToken,
         const FilePath& scratchPath,
         const boost::posix_time::time_duration& jobExpirationTime,
         const boost::posix_time::time_duration& jobPruneCheckTime,
         boost::shared_ptr<IFrameworkCommunicator> comms) :
   ApiBase(comms),
   kubernetesApi_(new KubernetesApi(comms->ioService(), apiUrl, authToken)),
   jobExpirationTime_(jobExpirationTime),
   jobPruneCheckTime_(jobPruneCheckTime), comms_(comms)
{
}

Error Api::init()
{
   Error error = ApiBase::init();
   if (error)
      return error;

   // initialize job repository
   jobRepository_.reset(new JobRepository());

   // initialize kubernetes api
   error = kubernetesApi_->initialize();
   if (error)
      return error;

   // bootstrap jobs - pull kubernetes jobs into memory for quick caching
   error = bootstrap();
   if (error)
      return error;

   // create kubernetes job status watcher to monitor for job updates
   // coming from the kubernetes api
   kubernetesJobStatusWatcher_.reset(
            new KubernetesJobStatusWatcher(jobRepository_, kubernetesApi_, notifier_));
   error = kubernetesJobStatusWatcher_->initialize();
   if (error)
      return error;

   restartPruneTimer();

   return Success();
}

JobStatusNotifierPtr Api::createJobStatusNotifier()
{
   // create job status notifier with no persistence
   // no job state is cached to disk since Kubernetes API is the source of truth
   return boost::make_shared<JobStatusNotifier>(JobPersistenceFunc());
}

Error Api::bootstrap()
{
   // synchronously pull down all jobs from kubernetes
   // we do this synchronously because we want to prevent
   // additional initialization if this fails
   Error error = Success();

   kubernetesApi_->getJobsSync(
    [&error, this](const json::Array& jobs)
    {
       for (const json::Value& val : jobs)
       {
          const json::Object& job = val.get_obj();
          JobPtr pJob;

          error = kubernetesJobObjectToJob(job, &pJob);
          if (!error)
          {
             jobRepository_->insertJob(pJob);
          }

          // fill in any details from exposed service for the job (if any)
          kubernetesApi_->getJobServiceSync(pJob->id,
           [&error, &pJob, this](const json::Object& service)
           {
              if (!service.empty())
                 error = fillJobWithKubernetesServiceData(pJob, service);
           },
           [&](const Error& err)
           {
              error = err;
           });
       }
    },
    [&](const Error& err)
    {
       error = err;
    });

   // prune any jobs that may have expired while the program was not running
   pruneExpiredJobs();

   return error;
}

void Api::restartPruneTimer()
{
   pruneTimer_.reset(new boost::asio::deadline_timer(comms_->ioService(),
                                                     jobPruneCheckTime_));
   pruneTimer_->async_wait(boost::bind(&Api::onPruneTimerCallback,
                                       boost::weak_ptr<Api>(boost::static_pointer_cast<Api>(shared_from_this())),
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
   boost::posix_time::ptime now = boost::posix_time::second_clock::universal_time();

   std::vector<JobPtr> jobs = jobRepository_->jobs();
   std::vector<JobPtr> pruneJobs ;

   // determine which jobs to prune
   for (const JobPtr& pJob : jobs)
   {
      // lock the job to ensure it is not updated while we are reading
      // its last update time
      boost::unique_lock<boost::mutex> jobLock = pJob->lock();

      if (pJob->status == Job::Status::Running)
         continue;

      if ((now - pJob->lastUpdateTime) > jobExpirationTime_)
         pruneJobs.push_back(pJob);
   }

   LOG_INFO_MESSAGE("Pruning " + safe_convert::numberToString(pruneJobs.size()) + " jobs");

   // prune the expired jobs
   SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());
   for (const JobPtr& pJob : pruneJobs)
   {
      auto pruneError = [pJob](const Error& error)
      {
         LOG_ERROR_MESSAGE("Could not prune job: " + pJob->id);
         LOG_ERROR(error);
      };

      kubernetesApi_->fullyDeleteJob(pJob->id,
       [=]()
       {
          util::debugLog([&]() { return "Pruned job " + pJob->id; });
          instance->jobRepository_->removeJob(pJob);
       },
       pruneError);
   }
}

bool Api::authUserForJob(uint64_t requestId, const std::string& username,
                         const std::string& jobId, JobPtr* ppJob)
{
   JobPtr pJob = jobRepository_->getJobById(jobId);

   if (!pJob || !pJob->userCanAccess(username))
   {
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::JobNotFound,
                                         "Job not found"));
      return false;
   }

   *ppJob = pJob;
   return true;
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
   if (!pJob->container)
   {
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::InvalidRequest,
                                         "container required"));
      return;
   }

   // translate the incoming job request to a kubernetes job object
   json::Object kubernetesJob;
   jobToKubernetesJobObject(pJob, &kubernetesJob);

   // post job to kubernetes api
   SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());
   kubernetesApi_->createJob(kubernetesJob,
    [=](const json::Object&)
    {
       // update job status for the newly created job
       boost::unique_lock<boost::mutex> jobLock = pJob->lock();
       instance->notifier_->updateJobStatus(jobLock, pJob, Job::Status::Pending, false);
       instance->jobRepository_->insertJob(pJob);

       // send the current job status back to the client
       json::Object outJobJson = pJob->toJson();
       instance->comms_->sendResponse(JobStateResponse(requestId, nextResponseId(), outJobJson));

       // determine which ports need to be exposed via a service, if any
       std::vector<ExposedPort> servicePorts;
       for (const ExposedPort& exposedPort : pJob->exposedPorts)
       {
          if (!exposedPort.publishedPort)
          {
             // this port should be randomly generated, thus needs a kubernetes service
             servicePorts.push_back(exposedPort);
          }
       }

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
                 // write stdin
                 instance->kubernetesApi_->writeStdinToJob(pUpdatedJob->id, pUpdatedJob->stdin,
                  [=]()
                  {
                     util::debugLog([&]() { return "Wrote stdin to job: " + pUpdatedJob->id; });
                  },
                  [=](const Error& error)
                  {
                     LOG_ERROR_MESSAGE("Could not write stdin for job: " + pUpdatedJob->id);
                     LOG_ERROR(error);
                 });
              }

              if (!servicePorts.empty())
              {
                 json::Object kubernetesService;
                 jobToKubernetesServiceObject(pUpdatedJob, &kubernetesService);

                 instance->kubernetesApi_->createService(kubernetesService,
                  [=](const json::Object& response)
                  {
                     // update job service port numbers with service data returned from kubernetes
                     Error error = fillJobWithKubernetesServiceData(pUpdatedJob, response);
                     if (error)
                     {
                        LOG_ERROR(error);
                        return;
                     }

                     util::debugLog([&]() { return "Successfully created service for job: " +
                                            pUpdatedJob->id; });

                  },
                  [=](const Error& error)
                  {
                     LOG_ERROR_MESSAGE("Could not create kubernetes service for job: " + pUpdatedJob->id);
                     LOG_ERROR(error);
                  });
              }
           }

           // stop listening to the job subscription as we no longer care about its status updates
           instance->removeJobSubscriptionHandle(subscriptionKey);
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

void Api::getJobState(uint64_t requestId,
                      const std::string& user,
                      const std::string& jobId,
                      const boost::posix_time::ptime& startTime,
                      const boost::posix_time::ptime& endTime,
                      const boost::optional<std::string>& optionalStatus,
                      const boost::optional<std::vector<std::string> >& optionalTags)
{
   std::vector<JobPtr> filteredJobs;

   bool superUser = user == "*";
   bool allJobs = jobId == "*";

   if (allJobs)
   {
      std::vector<JobPtr> jobs = jobRepository_->jobs();

      for (const JobPtr pJob : jobs)
      {
         if (superUser || pJob->user == user)
         {
            // filter out jobs based on time range
            if (startTime != boost::posix_time::not_a_date_time &&
                pJob->submissionTime < startTime)
            {
               continue;
            }

            if (endTime != boost::posix_time::not_a_date_time &&
                pJob->submissionTime > endTime)
            {
               continue;
            }

            // filter out job if it does not match all requested tags
            if (optionalTags)
            {
               if (!pJob->matchesTags(optionalTags.get()))
               {
                  continue;
               }
            }

            // filter out jobs that don't match required status
            if (optionalStatus)
            {
               if (!boost::iequals(pJob->status, optionalStatus.get()))
               {
                  continue;
               }
            }

            filteredJobs.push_back(pJob);
         }
      }
   }
   else
   {
      // check to make sure the requested job exists and that the user has access to it
      JobPtr pJob;
      if (!authUserForJob(requestId, user, jobId, &pJob))
         return;

      filteredJobs.push_back(pJob);
   }

   // convert jobs to json array and send response
   json::Array jobsJson;
   for (const JobPtr& pJob : filteredJobs)
   {
      boost::unique_lock<boost::mutex> lock = pJob->lock();
      jobsJson.push_back(pJob->toJson());
   }

   comms_->sendResponse(JobStateResponse(requestId, nextResponseId(), jobsJson));
}

boost::shared_ptr<ResourceUtilizationStream>
Api::createJobResourceUtilizationStream(uint64_t requestId,
                                        const JobPtr& pJob)
{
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
Api::createJobOutputStream(uint64_t requestId,
                           int outputType,
                           const JobPtr& pJob)
{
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

void Api::getJobNetwork(uint64_t requestId,
                        const std::string& username,
                        const std::string& jobId)
{
   JobPtr pJob;
   if (!authUserForJob(requestId, username, jobId, &pJob))
      return;

   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   // return network information for the job
   // both host and IP are IP addresses for this kubernetes implementation
   // as we do not rely on kube dns
   JobNetworkResponse response(requestId, nextResponseId(), pJob->host, {pJob->host});
   comms_->sendResponse(response);
}

void Api::controlJob(uint64_t requestId,
                     const std::string& username,
                     const std::string& jobId,
                     int operation)
{
   // verify user can access job
   JobPtr pJob;
   if (!authUserForJob(requestId, username, jobId, &pJob))
      return;

   // lock the state of the job while we attempt to change its state
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());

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
          if (pods.size() == 0)
          {
             comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                                ResponseError::InvalidJobState,
                                                "Job has no running pods"));
             return;
          }

          const json::Object& pod = pods.front().get_obj();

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
      case JobOperation::Suspend:
      {
         if (pJob->status != Job::Status::Running)
         {
            comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                               ResponseError::InvalidJobState,
                                               "Job must be running to suspend it"));
            return;
         }

         fetchPod(
          [=](const std::string& podName)
          {
             kubernetesApi_->execPod(podName, "kill -SIGSTOP -1",
              [=]()
              {
                 // kubernetes provides no way for us to truly know if the job is suspended
                 // use suspend/resume at your own risk
                 boost::unique_lock<boost::mutex> jobLock = pJob->lock();
                 instance->notifier_->updateJobStatus(jobLock, pJob, Job::Status::Suspended, false);
                 onSuccess();

              }, onError);
          });

         return;
      }
      case JobOperation::Resume:
      {
         if (pJob->status != Job::Status::Suspended)
         {
            comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                               ResponseError::InvalidJobState,
                                               "Job must be suspended to resume it"));
            return;
         }

         fetchPod(
          [=](const std::string& podName)
          {
             kubernetesApi_->execPod(podName, "kill -SIGCONT -1",
              [=]()
              {
                 // kubernetes provides no way for us to truly know if the job is no longer suspended
                 // use suspend/resume at your own risk
                 boost::unique_lock<boost::mutex> jobLock = pJob->lock();
                 instance->notifier_->updateJobStatus(jobLock, pJob, Job::Status::Running, false);
                 onSuccess();

              }, onError);
          });

         return;
      }
      case JobOperation::Stop:
      {
         if (pJob->status != Job::Status::Running)
         {
            comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                               ResponseError::InvalidJobState,
                                               "Job must be running to stop it"));
            return;
         }

         fetchPod(
          [=](const std::string& podName)
          {
             kubernetesApi_->execPod(podName, "kill -SIGTERM -1", onSuccess, onError);
          });

         return;
      }
      case JobOperation::Kill:
      {
         if (pJob->status != Job::Status::Running)
         {
            comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                               ResponseError::InvalidJobState,
                                               "Job must be running to kill it"));
            return;
         }

         kubernetesApi_->fullyDeleteJob(pJob->id, onSuccess, onError);

         return;
      }
      default:
      {
         // unsupported operation
         comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                            ResponseError::InvalidRequest,
                                            "Operation not supported"));
         return;
      }
   }
}

} // namespace kubernetes
} // namespace impls
} // namespace spawner
} // namespace rstudio
