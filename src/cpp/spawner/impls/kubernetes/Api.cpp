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
#include "KubernetesJob.hpp"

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

   error = kubernetesApi_->initialize();
   if (error)
      return error;

   // create job status notifier with no persistence
   // no job state is cached to disk since Kubernetes API is the source of truth
   notifier_.reset(new JobStatusNotifier(JobPersistenceFunc()));

   // create kubernetes job status watcher
   kubernetesJobStatusWatcher_.reset(new KubernetesJobStatusWatcher(kubernetesApi_, notifier_));
   error = kubernetesJobStatusWatcher_->initialize();
   if (error)
      return error;

   // create job status stream
   jobStatusStream_.reset(new JobStatusStream(notifier_,
                                              boost::bind(&Api::onJobStatusDataCallback,
                                                          boost::weak_ptr<Api>(shared_from_this()),
                                                          _1, _2)));
   jobStatusStream_->initialize();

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

void Api::saveJob(JobPtr pJob)
{
   // store job in memory
   boost::unique_lock<boost::shared_mutex> lock(jobsMutex_);
   jobs_.insert({pJob->id, pJob});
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
   SharedThis instance = shared_from_this();
   kubernetesApi_->createJob(kubernetesJob,
    [=](const json::Object& response)
    {
       // update job status for the newly created job
       boost::unique_lock<boost::mutex> jobLock = pJob->lock();
       instance->notifier_->updateJobStatus(jobLock, pJob, Job::Status::Pending, false);
       instance->saveJob(pJob);

       // send the current job status back to the client
       json::Object outJobJson = pJob->toJson();
       instance->comms_->sendResponse(JobStateResponse(requestId, nextResponseId(), outJobJson));

       // if we need to send stdin, send it to the container once it starts
       if (pJob->stdin.empty())
          return;

       JobStatusNotifier::SubscriptionHandle handle;
       handle = instance->notifier_->subscribeToJob(pJob->id,
        [=](JobPtr pUpdatedJob)
        {
           boost::unique_lock<boost::mutex> jobLock = pUpdatedJob->lock();

           if (pUpdatedJob->status == Job::Status::Running)
           {
              // write stdin
           }
        });
    },
    [=](const Error& error)
    {
       LOG_ERROR(error);
       instance->comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                                    ResponseError::UnknownError,
                                                    "Kubernetes API failure"));
    });
}

void Api::onJobStatusDataCallback(const boost::weak_ptr<Api>& weak,
                                  const std::vector<plugins::StreamSequence>& sequences,
                                  json::Object& object)
{
   // only invoke callback if the instance is still alive
   if (boost::shared_ptr<Api> instance = weak.lock())
   {
      instance->onJobStatusData(sequences, object);
   }
}

void Api::onJobStatusData(const std::vector<plugins::StreamSequence>& sequences, json::Object& object)
{
   // create a JobStatus response and send it to the framework
   JobStatusResponse response(nextResponseId(), sequences, object);
   comms_->sendResponse(response);
}

} // namespace kubernetes
} // namespace impls
} // namespace spawner
} // namespace rstudio
