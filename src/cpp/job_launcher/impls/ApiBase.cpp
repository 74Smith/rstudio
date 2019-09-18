/*
 * ApiBase.cpp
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

#include <impls/ApiBase.hpp>

#include <set>

#include <boost/algorithm/string.hpp>

#include <core/DateTime.hpp>
#include <core/SafeConvert.hpp>

#include <launcher/LauncherVersion.hpp>
#include <launcher/Util.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

using namespace core;

namespace {

void stampEncodedJobId(const JobPtr& pJob,
                       const std::string& encodedJobId)
{
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();
   pJob->miscData["encodedJobId"] = encodedJobId;
}

} // anonymouse namespace

Error ApiBase::init()
{
   comms_->registerRequestHandler((BootstrapRequestHandler)
                                  boost::bind(&ApiBase::handleBootstrapRequest, this, _1));
   comms_->registerRequestHandler((ClusterInfoRequestHandler)
                                  boost::bind(&ApiBase::handleGetClusterInfo, this, _1));
   comms_->registerRequestHandler((SubmitJobRequestHandler)
                                  boost::bind(&ApiBase::handleSubmitJob, this, _1));
   comms_->registerRequestHandler((JobStateRequestHandler)
                                  boost::bind(&ApiBase::handleGetJobState, this, _1));
   comms_->registerRequestHandler((JobStatusRequestHandler)
                                  boost::bind(&ApiBase::handleGetJobStatus, this, _1));
   comms_->registerRequestHandler((JobControlRequestHandler)
                                  boost::bind(&ApiBase::handleControlJob, this, _1));
   comms_->registerRequestHandler((JobOutputRequestHandler)
                                  boost::bind(&ApiBase::handleGetJobOutput, this, _1));
   comms_->registerRequestHandler((JobResourceUtilizationRequestHandler)
                                  boost::bind(&ApiBase::handleGetJobResourceUtilization, this, _1));
   comms_->registerRequestHandler((JobNetworkRequestHandler)
                                  boost::bind(&ApiBase::handleGetJobNetwork, this, _1));

   // create job status notifier
   notifier_ = createJobStatusNotifier();

   // create job repo for querying state of jobs
   jobRepository_ = createJobRepository();

   // create job status stream
   jobStatusStream_.reset(
            new JobStatusStream(jobRepository_,
                                notifier_,
                                boost::bind(&ApiBase::onJobStatusDataCallback,
                                            boost::weak_ptr<ApiBase>(shared_from_this()),
                                            _1, _2)));
   jobStatusStream_->initialize();

   return Success();
}

void ApiBase::handleBootstrapRequest(boost::shared_ptr<BootstrapRequest> request)
{
   if (version::kPluginApiVersionMajor != request->majorVersion)
   {
      std::string launcherVersion =
         std::to_string(request->majorVersion) + "." +
         std::to_string(request->minorVersion) + "." +
         std::to_string(request->patch);
      comms_->sendResponse(
         ErrorResponse(
            request->requestId,
            nextResponseId(),
            ResponseError::UnsupportedVersion,
            "The plugin supports API version " +
            std::to_string(version::kPluginApiVersionMajor) +
            ".X.XXXX. The launcher's API version is " +
            launcherVersion));
   }
   else
   {
      onBootstrapRequest(request->requestId);
   }
}

void ApiBase::handleGetClusterInfo(boost::shared_ptr<ClusterInfoRequest> request)
{
   getClusterInfo(request->requestId, request->username);
}

void ApiBase::handleSubmitJob(boost::shared_ptr<SubmitJobRequest> request)
{
   uint64_t requestId = request->requestId;
   const json::Object& jobJson = request->job;

   // parse the job
   JobPtr pJob;
   Error error = Job::fromJson(jobJson, &pJob);

   if (error)
   {
      std::string errorMessage = "Invalid job object: " + error.getProperty("description");
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::InvalidRequest, errorMessage));
      return;
   }

   std::string username = request->username;

   // validate job username
   // if auth is turned off or the request was sent by a super user, request username will be "*"
   // in that case, we need to turn to the json payload to determine what the job user is
   if (username == "*")
      username = pJob->user;
   else
   {
      // force the username on the job to be that of the submitting user
      // otherwise, users could tag jobs as whoever they want
      pJob->user = username;
   }

   if (username.empty())
   {
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::InvalidRequest, "Username must not be empty"));
      return;
   }

   // guard against the user specifying the super-user - this should only be used on the requests
   // from the framework for indicating special permissions - it is not usable on the actual job object
   if (username == "*")
   {
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::InvalidRequest, "Username invalid - wildcard not supported"));
      return;
   }

   submitJob(requestId, request->username, pJob);
}

void ApiBase::handleGetJobState(boost::shared_ptr<JobStateRequest> request)
{
   uint64_t requestId = request->requestId;
   const std::string& user = request->username;
   const std::string& jobId = request->jobId;

   const boost::optional<std::set<std::string> >& optionalFields = request->fields;
   const boost::optional<std::vector<std::string> >& optionalStatuses = request->statuses;
   const boost::optional<std::vector<std::string> >& optionalTags = request->tags;

   // parse date ranges
   const boost::optional<std::string>& optionalStartTime = request->startTime;
   const boost::optional<std::string>& optionalEndTime = request->endTime;

   boost::posix_time::ptime startTime;
   boost::posix_time::ptime endTime;

   if (optionalStartTime)
   {
      if (!date_time::parseUtcTimeFromIso8601String(optionalStartTime.get(), &startTime))
      {
         comms_->sendResponse(ErrorResponse(request->requestId, nextResponseId(),
                                            ResponseError::InvalidRequest,
                                            "Invalid start time"));
         return;
      }
   }

   if (optionalEndTime)
   {
      if (!date_time::parseUtcTimeFromIso8601String(optionalEndTime.get(), &endTime))
      {
         comms_->sendResponse(ErrorResponse(request->requestId, nextResponseId(),
                                            ResponseError::InvalidRequest,
                                            "Invalid end time"));
         return;
      }
   }

   util::debugLog([&]
   {
      std::string statuses = "none";
      if (optionalStatuses)
         statuses = boost::algorithm::join(optionalStatuses.get(), ", ");

       return "Received getJobState request for " + user +
              ": jobID: " + jobId +
              " startTime: " + (optionalStartTime ? optionalStartTime.get() : "none") +
              " endTime: " + (optionalEndTime ? optionalEndTime.get() : "none") +
              " statuses: " + statuses;
   });

   std::vector<JobPtr> filteredJobs;

   bool superUser = user == "*";
   bool allJobs = jobId == "*";

   if (allJobs)
   {
      // copy job ptrs to a temporary - this is done for maximum speed
      // since job state requests could be frequent
      // this allows us to perform expensive comparisons on the copy instead of keeping
      // the underlying collection locked, preventing new jobs from being submitted
      std::vector<JobPtr> jobs = jobRepository_->jobs(user);

      for (auto iter = jobs.begin(); iter != jobs.end(); ++iter)
      {
         const JobPtr& job = *iter;

         if (superUser || job->user == user)
         {
            // filter out jobs based on time range
            if (startTime != boost::posix_time::not_a_date_time &&
                job->submissionTime < startTime)
            {
               continue;
            }

            if (endTime != boost::posix_time::not_a_date_time &&
                job->submissionTime > endTime)
            {
               continue;
            }

            // filter out job if it does not match all requested tags
            if (optionalTags)
            {
               if (!job->matchesTags(optionalTags.get()))
               {
                  continue;
               }
            }

            // filter out jobs that don't match one of the required statuses
            if (optionalStatuses)
            {
               bool matches = false;
               for (const std::string& status : optionalStatuses.get())
               {
                  if (boost::iequals(job->status, status))
                  {
                     matches = true;
                  }
               }

               if (!matches)
               {
                  continue;
               }
            }

            filteredJobs.push_back(job);
         }
      }
   }
   else
   {
      // check to make sure the requested job exists and that the user has access to it
      JobPtr pJob;
      if (!getJob(requestId, jobId, user, &pJob))
         return;

      filteredJobs.push_back(pJob);
   }

   // convert jobs to json array and send response
   json::Array jobsJson;
   for (const JobPtr& job : filteredJobs)
   {
      boost::unique_lock<boost::mutex> lock = job->lock();
      jobsJson.push_back(job->toJson());
   }

   if (optionalFields)
   {
      // only serialize the desired fields (and id as it is required!)
      std::set<std::string> fields = optionalFields.get();
      fields.insert("id");

      for (json::Value jobJson : jobsJson)
      {
         json::Object jobObj = jobJson.get_obj();

         for (auto iter = jobObj.begin(); iter != jobObj.end();)
         {
            if (fields.count((*iter).name()) == 0)
            {
               iter = jobObj.erase(iter);
            }
            else
            {
               ++iter;
            }
         }
      }
   }

   comms_->sendResponse(JobStateResponse(requestId, nextResponseId(), jobsJson));
}

template <typename T>
std::string ApiBase::getStreamKey(uint64_t requestId, const std::string& jobId)
{
   return jobId;
}

template <>
std::string ApiBase::getStreamKey<OutputStream>(uint64_t requestId, const std::string& jobId)
{
   std::string mapKey = safe_convert::numberToString(requestId) + "." + jobId;
   return mapKey;
}

template <typename T>
void ApiBase::logStreamFree(const std::string& jobId)
{
   util::debugLog([&]() { return "Final subscriber of unknown stream for job " + jobId +
                                 " has disconnected - freeing stream"; });
}

template <>
void ApiBase::logStreamFree<ResourceUtilizationStream>(const std::string& jobId)
{
   util::debugLog([&]() { return "Final subscriber of resource utilization stream for job " + jobId +
                                 " has disconnected - freeing stream"; });
}

template <>
void ApiBase::logStreamFree<OutputStream>(const std::string& jobId)
{
   util::debugLog([&]() { return "Final subscriber of output stream for job " + jobId +
                                 " has disconnected - freeing stream"; });
}

void ApiBase::handleGetJobStatus(boost::shared_ptr<JobStatusRequest> request)
{
   const std::string& username = request->username;
   const std::string& jobId = request->jobId;
   uint64_t requestId = request->requestId;
   bool cancel = request->cancel;

   util::debugLog([&]{return "Received getJobStatus request for " + username +
                             ": jobID: " + jobId + " cancel: " + (cancel ? "true" : "false");});

   // remove this request from the stream
   if (cancel)
   {
      util::debugLog([&]{return "Removing request id " + safe_convert::numberToString(requestId) +
                                " from job status stream";});
      cancelJobStatusStream(requestId, jobId);
      return;
   }

   util::debugLog([&]{return "Adding request id " + safe_convert::numberToString(request->requestId) +
                             " to job status stream for job " + jobId;});

   startJobStatusStream(requestId, username, jobId);
}

void ApiBase::onJobStatusDataCallback(const boost::weak_ptr<ApiBase>& weak,
                                      const std::vector<plugins::StreamSequence>& sequences,
                                      json::Object& object)
{
   // only invoke callback if the instance is still alive
   if (boost::shared_ptr<ApiBase> instance = weak.lock())
   {
      instance->onJobStatusData(sequences, object);
   }
}

void ApiBase::onJobStatusData(const std::vector<plugins::StreamSequence>& sequences,
                              json::Object& object)
{
   // create a JobStatus response and send it to the framework
   JobStatusResponse response(nextResponseId(), sequences, object);
   comms_->sendResponse(response);
}

void ApiBase::handleControlJob(boost::shared_ptr<JobControlRequest> request)
{
   uint64_t requestId = request->requestId;
   const std::string& username = request->username;
   const std::string& jobId = request->jobId;
   int operation = request->operation;

   util::debugLog([&]{return "Received controlJob request for " + username +
                             ": jobID: " + jobId + " operation " + safe_convert::numberToString(operation);});

   // verify user can access job
   JobPtr pJob;
   if (!getJob(requestId, jobId, username, &pJob))
      return;

   // Validate that the action is valid based on the job state.
   switch (operation)
   {
      case JobOperation::Cancel:
      {
         if (pJob->status != Job::Status::Pending)
         {
            comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                               ResponseError::InvalidJobState,
                                               "Job must be pending to cancel it"));
            return;
         }
         break;
      }
      case JobOperation::Suspend:
      {
         if (pJob->status != Job::Status::Running)
         {
            comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                               ResponseError::InvalidJobState,
                                               "Job must be running to suspend it"));
            return;
         }
         break;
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
         break;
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
         break;
      }
      case JobOperation::Kill:
      {
         if ((pJob->status != Job::Status::Running) && (pJob->status != Job::Status::Suspended))
         {
            comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                               ResponseError::InvalidJobState,
                                               "Job must be running to kill it"));
            return;
         }
         break;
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


   controlJob(requestId, operation, pJob);
}

void ApiBase::handleGetJobOutput(boost::shared_ptr<JobOutputRequest> request)
{
   uint64_t requestId = request->requestId;
   const std::string& username = request->username;
   const std::string& jobId = request->jobId;
   int outputType = request->outputType;
   bool cancel = request->cancel;

   util::debugLog([&]{return "Received getJobOutput request for " + username +
                             ": jobID: " + jobId + " outputType: " + safe_convert::numberToString(outputType) +
                             " cancel: " + (cancel ? "true" : "false");});

   // stop the existing output stream (if any)
   if (cancel)
   {
      cancelStream<OutputStream>(requestId, jobId,
                                 getStreamKey<OutputStream>(requestId, jobId),
                                 outputStreamsMutex_, outputStreams_);
      return;
   }

   // check to make sure the requested job exists and that the user has access to it
   JobPtr pJob;
   if (!getJob(requestId, jobId, username, &pJob))
      return;

   boost::shared_ptr<OutputStream> stream = createJobOutputStream(requestId, outputType, pJob);
   if (!stream)
       return;

   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   // if the job is not pending, start the stream
   // otherwise, start it later when the job is no longer pending
   boost::shared_ptr<bool> pStreamStarted = boost::make_shared<bool>(false);

   if (pJob->status != Job::Status::Pending)
   {
      // attempt to start the stream
      Error error = stream->init();
      if (error)
      {
         LOG_ERROR(error);
         sendJobOutputNotFoundError(requestId);
         return;
      }

      *pStreamStarted = true;
   }

   // successfully created and initialized stream - save it
   boost::unique_lock<boost::shared_mutex> lock(outputStreamsMutex_);
   outputStreams_.insert({getStreamKey<OutputStream>(requestId, jobId), stream});

   // listen for job status changes for this job
   JobStatusNotifier::SubscriptionHandle handle =
         notifier_->subscribeToJob(jobId, [this, requestId, jobId, pStreamStarted] (JobPtr job)
   {
      boost::unique_lock<boost::mutex> jobLock = job->lock();

      // the stream has not yet been started and the job just started running
      // start the stream. this ensures that the stream is not stopped/started
      // if a job enters a non-terminal, non-running state like pause
      if (job->status == Job::Status::Running && !(*pStreamStarted))
      {
         std::string streamKey = getStreamKey<OutputStream>(requestId, jobId);

         boost::unique_lock<boost::shared_mutex> lock(outputStreamsMutex_);

         const auto iter = outputStreams_.find(streamKey);
         if (iter == outputStreams_.end())
            return; // stream was already freed - do nothing

         boost::shared_ptr<OutputStream> stream = iter->second;

         Error error = stream->init();
         if (error)
         {
            LOG_ERROR(error);
            sendJobOutputNotFoundError(requestId);
            return;
         }

         *pStreamStarted = true;
      }

      // if the job transitioned to a terminal state, stop the stream
      else if (job->status == Job::Status::Finished ||
               job->status == Job::Status::Killed ||
               job->status == Job::Status::Canceled)
      {
         std::string streamKey = getStreamKey<OutputStream>(requestId, jobId);

         boost::unique_lock<boost::shared_mutex> lock(outputStreamsMutex_);

         // destroy the job status stream handle so this callback is never invoked again
         // for this particular output stream for the job
         outputStreamHandles_.erase(getStreamKey<OutputStream>(requestId, jobId));

         // cancel the output stream itself
         const auto iter = outputStreams_.find(streamKey);
         if (iter == outputStreams_.end())
            return; // stream was already freed - do nothing

         boost::shared_ptr<OutputStream> stream = iter->second;

         outputStreams_.erase(iter);
         lock.unlock();

         stream->endStream();
      }
   });

   // save the job status stream handle to be canceled when the main stream is canceled
   outputStreamHandles_.insert({getStreamKey<OutputStream>(requestId, jobId), handle});
}

void ApiBase::handleGetJobResourceUtilization(boost::shared_ptr<JobResourceUtilizationRequest> request)
{
   uint64_t requestId = request->requestId;
   const std::string& username = request->username;
   const std::string& jobId = request->jobId;
   const std::string& encodedJobId = request->encodedJobId;
   bool cancel = request->cancel;

   util::debugLog([&]{return "Received getJobResourceUtilization request for " + username +
                             ": jobID: " + jobId + " cancel: " + (cancel ? "true" : "false");});

   // stop the existing resource stream (if any)
   if (cancel)
   {
      cancelStream<ResourceUtilizationStream>(requestId, jobId,
                                              getStreamKey<ResourceUtilizationStream>(requestId, jobId),
                                              resourceStreamsMutex_, resourceStreams_);
      return;
   }

   // check to make sure the requested job exists and that the user has access to it
   JobPtr pJob;
   if (!getJob(requestId, jobId, username, &pJob))
      return;

   // stamp the job with its encoded job id, so it can be used by any impls that need it
   // (such as for proxying to other launchers, used by local launcher plugin)
   stampEncodedJobId(pJob, encodedJobId);

   // grab exclusive access to the stream mutex to ensure that
   // it is impossible for a new stream to be created twice
   boost::unique_lock<boost::shared_mutex> uniqueLock(resourceStreamsMutex_);
   ResourceUtilizationStreamMap::iterator streamIter = resourceStreams_.find(jobId);
   if (streamIter == resourceStreams_.end())
   {
      boost::shared_ptr<ResourceUtilizationStream> stream =
            createJobResourceUtilizationStream(requestId, pJob);

      if (!stream)
         return;

      // attempt to start the stream
      Error error = stream->init();
      if (error)
      {
         LOG_ERROR(error);
         sendJobNotRunningError(requestId);
         return;
      }

      // successfully created and initialized stream - save it
      std::string mapkey = getStreamKey<ResourceUtilizationStream>(requestId, jobId);
      resourceStreams_.insert({mapkey, stream});
   }
   else
   {
      // add request to existing stream
      util::debugLog([&]() { return "Attaching request " + safe_convert::numberToString(requestId) +
                             " to existing resource utilization stream"; });

      streamIter->second->addRequestId(requestId);
   }
}

void ApiBase::onResourceDataCallback(const boost::weak_ptr<ApiBase>& weak,
                                     uint64_t requestId,
                                     const std::string& jobId,
                                     const std::vector<plugins::StreamSequence>& sequences,
                                     json::Object& object, bool complete)
{
   // only ivoke instance method if instance has not been freed
   if (boost::shared_ptr<ApiBase> instance = weak.lock())
   {
      instance->onResourceData(requestId, jobId, sequences, object, complete);
   }
}

void ApiBase::onResourceData(uint64_t requestId, const std::string& jobId,
                             const std::vector<StreamSequence>& sequences,
                             json::Object &object, bool complete)
{
   // create a resource util response and send it to the framework
   JobResourceUtilizationResponse response(nextResponseId(), complete, sequences, object);
   comms_->sendResponse(response);

   // if the stream is complete, cancel it (free it)
   if (complete)
   {
      util::debugLog([&]() { return "Resource utilization stream for job " + jobId +
                             " has completed - freeing stream"; });

      cancelStream<ResourceUtilizationStream>(requestId, jobId,
                                              getStreamKey<ResourceUtilizationStream>(requestId, jobId),
                                              resourceStreamsMutex_, resourceStreams_, complete);
   }
}

void ApiBase::handleGetJobNetwork(boost::shared_ptr<JobNetworkRequest> request)
{
   uint64_t requestId = request->requestId;
   const std::string& username = request->username;
   const std::string& jobId = request->jobId;

   util::debugLog([&]{return "Received getJobNetwork request for " + username +
                             ": jobID: " + safe_convert::numberToString(jobId);});

   // ensure user can access job
   JobPtr pJob;
   if (!getJob(requestId, jobId, username, &pJob))
      return;

   getJobNetwork(requestId, pJob);
}

void ApiBase::onBootstrapRequest(uint64_t requestId)
{
   // most plugins should not need to implement this, so
   // we provide the default implementation here
   BootstrapResponse response(requestId, nextResponseId());
   comms_->sendResponse(response);
}

void ApiBase::getClusterInfo(uint64_t requestId,
                             const std::string& username)
{
   LOG_ERROR_MESSAGE("getClusterInfo not implemented");
}

void ApiBase::submitJob(uint64_t requestId,
                        const std::string& username,
                        JobPtr pJob)
{
   LOG_ERROR_MESSAGE("submitJob not implemented");
}

void ApiBase::startJobStatusStream(uint64_t requestId,
                                   const std::string& username,
                                   const std::string& jobId)
{
   // check to make sure the requested job exists and that the user has access to it
   if (jobId != "*")
   {
      JobPtr pJob;
      if (!getJob(requestId, jobId, username, &pJob))
         return;
   }

   jobStatusStream_->addRequestId(requestId, username, jobId);
}

void ApiBase::cancelJobStatusStream(uint64_t requestId,
                                    const std::string& jobId)
{
   jobStatusStream_->removeRequestId(requestId);
}

void ApiBase::controlJob(uint64_t requestId,
                         int operation,
                         const JobPtr& pJob)
{
   LOG_ERROR_MESSAGE("controlJob not implemented");
}

boost::shared_ptr<OutputStream>
ApiBase::createJobOutputStream(uint64_t requestId,
                               int outputType,
                               const JobPtr& pJob)
{
   LOG_ERROR_MESSAGE("createJobOutputStream not implemented");
   return boost::shared_ptr<OutputStream>();
}

void ApiBase::onOutputDataCallback(boost::weak_ptr<ApiBase> weak,
                                   uint64_t requestId,
                                   const std::string& jobId,
                                   json::Object& outputObj,
                                   bool complete)
{
   // only ivoke instance method if instance has not been freed
   if (boost::shared_ptr<ApiBase> instance = weak.lock())
   {
      instance->onOutputData(requestId, jobId, outputObj, complete);
   }
}

void ApiBase::onOutputData(uint64_t requestId,
                           const std::string& jobId,
                           json::Object& outputObj,
                           bool complete)
{
   // create an output response and send it to the framework
   JobOutputResponse response(requestId, nextResponseId(), outputObj, complete);
   comms_->sendResponse(response);

   // if the stream is complete, remove it from the stream collection
   if (complete)
   {
      util::debugLog([&]() { return "Output stream for job " + jobId +
                             " has completed - freeing stream"; });

      cancelStream<OutputStream>(requestId, jobId,
                                 getStreamKey<OutputStream>(requestId, jobId),
                                 outputStreamsMutex_, outputStreams_, complete);
   }
}

void ApiBase::onOutputErrorCallback(boost::weak_ptr<ApiBase> weak,
                                    uint64_t requestId,
                                    const std::string& jobId)
{
   // only ivoke instance method if instance has not been freed
   if (boost::shared_ptr<ApiBase> instance = weak.lock())
   {
      // error means the output could not be found - let user know
      instance->sendJobOutputNotFoundError(requestId);

      util::debugLog([&]() { return "Output stream for job " + jobId +
                             " encountered an error - freeing stream"; });

      instance->cancelStream<OutputStream>(requestId, jobId,
                                           instance->getStreamKey<OutputStream>(requestId, jobId),
                                           instance->outputStreamsMutex_, instance->outputStreams_);
   }
}

boost::shared_ptr<ResourceUtilizationStream>
ApiBase::createJobResourceUtilizationStream(uint64_t requestId,
                                            const JobPtr& pJob)
{
   LOG_ERROR_MESSAGE("createJobResourceUtilizationStream not implemented");
   return boost::shared_ptr<ResourceUtilizationStream>();
}

void ApiBase::getJobNetwork(uint64_t requestId,
                            const JobPtr& pJob)
{
   LOG_ERROR_MESSAGE("getJobNetwork not implemented");
}

void ApiBase::sendJobNotRunningError(uint64_t requestId)
{
   comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                      ResponseError::JobNotRunning,
                                      "The job is not currently running"));
}

void ApiBase::sendJobOutputNotFoundError(uint64_t requestId)
{
   comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                      ResponseError::JobOutputNotFound,
                                      "The job output could not be found"));
}

bool ApiBase::validateLimit(uint64_t requestId,
                            double limit,
                            const std::string& requestedLimit,
                            const std::string& limitName)
{
   double requestedValue = safe_convert::stringTo(requestedLimit, 0.0);
   if (requestedValue <= 0.0)
   {
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::InvalidRequest,
                                         "Specified " + limitName + " resource limit invalid. "
                                                                    "Must be a positive non-zero number."));
      return false;
   }

   if (limit != 0.0 && requestedValue > limit)
   {
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::InvalidRequest,
                                         "Specified " + limitName + " resource limit invalid. "
                                                                    "Must be a positive non-zero number which is less than or equal to " +
                                         safe_convert::numberToString(limit)));
      return false;
   }

   return true;
}

bool ApiBase::getJob(uint64_t requestId,
                     const std::string& jobId,
                     const std::string& user,
                     JobPtr* ppJob)
{
   *ppJob = jobRepository_->getJobById(jobId, user);

   if (!*ppJob)
   {
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::JobNotFound,
                                         "Job not found"));

      return false;
   }

   return true;
}

bool ApiBase::getUserGroups(uint64_t requestId,
                            const std::string& username,
                            std::vector<system::group::Group>* pGroups)
{
   // if auth is disabled or the super user is making the request,
   // we do not care about groups - they have no limits
   if (username == "*")
      return true;

   Error error = system::group::userGroups(username, pGroups);
   if (error)
   {
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::UnknownError,
                                         "Could not get groups for user " + username));
      return false;
   }

   return true;
}

} // namespace impls
} // namespace job_launcher
} // namespace rstudio
