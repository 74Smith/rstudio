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

#include <core/DateTime.hpp>
#include <core/SafeConvert.hpp>

#include <impls/ApiBase.hpp>
#include <impls/OutputStream.hpp>
#include <impls/ResourceUtilizationStream.hpp>

#include <spawner/Util.hpp>

namespace rstudio {
namespace spawner {
namespace impls {

using namespace core;

Error ApiBase::init()
{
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

   return Success();
}

void ApiBase::handleGetClusterInfo(boost::shared_ptr<ClusterInfoRequest> request)
{
   getClusterInfo(request->requestId);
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

   // get username to run the job as
   std::string username = request->username;

   // if auth is turned off or the request was sent by a super user, request username will be "*"
   // in that case, we need to turn to the json payload to determine what user to launch the process as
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

   submitJob(requestId, pJob);
}

void ApiBase::handleGetJobState(boost::shared_ptr<JobStateRequest> request)
{
   const boost::optional<std::string>& optionalStatus = request->status;
   const boost::optional<std::vector<std::string> >& optionalTags = request->tags;
   uint64_t requestId = request->requestId;
   const std::string& user = request->username;
   const std::string& jobId = request->jobId;

   // parse date ranges
   const boost::optional<std::string>& optionalStartTime = request->startTime;
   const boost::optional<std::string>& optionalEndTime = request->endTime;

   boost::posix_time::ptime startTime;
   boost::posix_time::ptime endTime;

   if (optionalStartTime)
   {
      if (!date_time::parseUtcTimeFromFormatString(optionalStartTime.get(),
                                                   "%Y-%m-%dT%H:%M:%S%F",
                                                   &startTime))
      {
         comms_->sendResponse(ErrorResponse(request->requestId, nextResponseId(),
                                            ResponseError::InvalidRequest,
                                            "Invalid start time"));
         return;
      }
   }

   if (optionalEndTime)
   {
      if (!date_time::parseUtcTimeFromFormatString(optionalEndTime.get(),
                                                   "%Y-%m-%dT%H:%M:%S%F",
                                                   &endTime))
      {
         comms_->sendResponse(ErrorResponse(request->requestId, nextResponseId(),
                                            ResponseError::InvalidRequest,
                                            "Invalid end time"));
         return;
      }
   }

   util::debugLog([&]{return "Received getJobState request for " + user +
                             ": jobID: " + jobId +
                             " startTime: " + (optionalStartTime ? optionalStartTime.get() : "none") +
                             " endTime: " + (optionalEndTime ? optionalEndTime.get() : "none") +
                             " status: " + (optionalStatus ? optionalStatus.get() : "none");});

   getJobState(requestId, user, jobId, startTime, endTime, optionalStatus, optionalTags);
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

void ApiBase::handleControlJob(boost::shared_ptr<JobControlRequest> request)
{
   uint64_t requestId = request->requestId;
   const std::string& username = request->username;
   const std::string& jobId = request->jobId;
   int operation = request->operation;

   util::debugLog([&]{return "Received controlJob request for " + username +
                             ": jobID: " + jobId + " operation " + safe_convert::numberToString(operation);});

   controlJob(requestId, username, jobId, operation);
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
      cancelJobOutputStream(requestId, jobId);
      return;
   }

   startJobOutputStream(requestId, username, jobId, outputType);
}

void ApiBase::handleGetJobResourceUtilization(boost::shared_ptr<JobResourceUtilizationRequest> request)
{
   uint64_t requestId = request->requestId;
   const std::string& username = request->username;
   const std::string& jobId = request->jobId;
   bool cancel = request->cancel;

   util::debugLog([&]{return "Received getJobResourceUtilization request for " + username +
                             ": jobID: " + jobId + " cancel: " + (cancel ? "true" : "false");});

   // stop the existing resource stream (if any)
   if (cancel)
   {
      cancelJobResourceUtilizationStream(requestId, jobId);
      return;
   }

   startJobResourceUtilizationStream(requestId, username, jobId);
}

void ApiBase::handleGetJobNetwork(boost::shared_ptr<JobNetworkRequest> request)
{
   uint64_t requestId = request->requestId;
   const std::string& username = request->username;
   const std::string& jobId = request->jobId;

   util::debugLog([&]{return "Received getJobNetwork request for " + username +
                             ": jobID: " + safe_convert::numberToString(jobId);});

   getJobNetwork(requestId, username, jobId);
}

void ApiBase::getClusterInfo(uint64_t requestId)
{
   LOG_ERROR_MESSAGE("getClusterInfo not implemented");
}

void ApiBase::submitJob(uint64_t requestId,
                        JobPtr pJob)
{
   LOG_ERROR_MESSAGE("submitJob not implemented");
}

void ApiBase::getJobState(uint64_t requestId,
                          const std::string& user,
                          const std::string& jobId,
                          const boost::posix_time::ptime& startTime,
                          const boost::posix_time::ptime& endTime,
                          const boost::optional<std::string>& optionalStatus,
                          const boost::optional<std::vector<std::string> >& optionalTags)
{
   LOG_ERROR_MESSAGE("getJobState not implemented");
}

void ApiBase::startJobStatusStream(uint64_t requestId,
                                   const std::string& username,
                                   const std::string& jobId)
{
   LOG_ERROR_MESSAGE("startJobStatusStream not implemented");
}

void ApiBase::cancelJobStatusStream(uint64_t requestId,
                                    const std::string& jobId)
{
   LOG_ERROR_MESSAGE("cancelJobStatusStream not implemented");
}

void ApiBase::controlJob(uint64_t requestId,
                         const std::string& username,
                         const std::string& jobId,
                         int operation)
{
   LOG_ERROR_MESSAGE("controlJob not implemented");
}

void ApiBase::startJobOutputStream(uint64_t requestId,
                                   const std::string& username,
                                   const std::string& jobId,
                                   int outputType)
{
   LOG_ERROR_MESSAGE("startJobOutputStream not implemented");
}

void ApiBase::cancelJobOutputStream(uint64_t requestId,
                                    const std::string& jobId)
{
   LOG_ERROR_MESSAGE("cancelJobOutputStream not implemented");
}

void ApiBase::startJobResourceUtilizationStream(uint64_t requestId,
                                                const std::string& username,
                                                const std::string& jobId)
{
   LOG_ERROR_MESSAGE("startJobResourceUtilizationStream not implemented");
}

void ApiBase::cancelJobResourceUtilizationStream(uint64_t requestId,
                                                const std::string& jobId)
{
   LOG_ERROR_MESSAGE("cancelJobResourceUtilizationStream not implemented");
}

void ApiBase::getJobNetwork(uint64_t requestId,
                            const std::string& username,
                            const std::string& jobId)
{
   LOG_ERROR_MESSAGE("getJobNetwork not implemented");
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

} // namespace impls
} // namespace spawner
} // namespace rstudio
