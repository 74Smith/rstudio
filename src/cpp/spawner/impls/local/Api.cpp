/*
 * Api.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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
#include <core/FileSerializer.hpp>
#include <core/http/SecureCookie.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>
#include <core/SafeConvert.hpp>
#include <core/StringUtils.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/FileMode.hpp>
#include <core/system/PosixUser.hpp>
#include <core/system/ShellUtils.hpp>

#include <spawner/Util.hpp>

#include "Api.hpp"
#include "ProcessSpawner.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

using namespace core;
using namespace core::system;
using namespace plugins;

Api::Api(const FilePath& scratchPath,
         bool saveUnspecifiedOutput,
         const boost::posix_time::time_duration& jobExpirationTime,
         const boost::posix_time::time_duration& jobPruneCheckTime,
         boost::shared_ptr<IFrameworkCommunicator> comms,
         core::system::AsioProcessSupervisor& supervisor) :
   scratchPath_(scratchPath), saveUnspecifiedOutput_(saveUnspecifiedOutput),
   jobExpirationTime_(jobExpirationTime), jobPruneCheckTime_(jobPruneCheckTime),
   comms_(comms), supervisor_(supervisor), responseId_(0)
{
}

Error Api::init()
{
   comms_->registerRequestHandler((ClusterInfoRequestHandler)boost::bind(&Api::getClusterInfo, this, _1));
   comms_->registerRequestHandler((SubmitJobRequestHandler)boost::bind(&Api::submitJob, this, _1));
   comms_->registerRequestHandler((JobStateRequestHandler)boost::bind(&Api::getJobState, this, _1));
   comms_->registerRequestHandler((JobStatusRequestHandler)boost::bind(&Api::getJobStatus, this, _1));
   comms_->registerRequestHandler((JobControlRequestHandler)boost::bind(&Api::controlJob, this, _1));
   comms_->registerRequestHandler((JobOutputRequestHandler)boost::bind(&Api::getJobOutput, this, _1));
   comms_->registerRequestHandler((JobResourceUtilizationRequestHandler)
                                  boost::bind(&Api::getJobResourceUtilization, this, _1));

   // setup jobs directory
   createJobsDirectory();

   // setup output path if necessary
   if (saveUnspecifiedOutput_)
      createOutputDirectory();

   Error error = bootstrap();
   if (error)
      return error;

   restartPruneTimer();

   return Success();
}

Error Api::createJobsDirectory()
{
   jobsPath_ = FilePath(scratchPath_.childPath("jobs").absolutePath());

   // ensure path exists
   Error error = jobsPath_.ensureDirectory();
   if (error)
      return error;

   // change its file permissions so that only the current user has access
   // this will prevent users of the system for peeking/modifying others' jobs
   error = core::system::changeFileMode(jobsPath_, core::system::UserReadWriteExecuteMode);
   if (error)
      return error;

   return Success();
}

Error Api::createOutputDirectory()
{
   outputPath_ = FilePath(scratchPath_.childPath("output").absolutePath());

   // ensure path exists
   Error error = outputPath_.ensureDirectory();
   if (error)
      return error;

   // change its file permissions so that everyone has full access
   // this will allow users to create their own output directories, but keep their output
   // hidden from other users
   error = core::system::changeFileMode(outputPath_, core::system::EveryoneReadWriteExecuteMode);
   if (error)
      return error;

   return Success();
}

FilePath Api::getUserOutputDirectory(const std::string &username)
{
   return outputPath_.complete(username);
}

Error Api::ensureUserOutputDirectory(const std::string& username)
{
   FilePath userOutputPath = getUserOutputDirectory(username);
   if (userOutputPath.exists())
      return Success();

   // spawn a process impersonating the user to create the directory
   ProcessResult result;
   Error error = ProcessSpawner::runCommand("mkdir " + userOutputPath.absolutePath() +
                                            " && chmod 700 " + userOutputPath.absolutePath(),
                                            username, &result);

   if (error)
   {
      LOG_ERROR_MESSAGE("Could not create output directory " + userOutputPath.absolutePath() +
                        " for user " + username);
      return error;
   }

   if (result.exitStatus != 0)
   {
      LOG_ERROR_MESSAGE("Creating output directory " + userOutputPath.absolutePath() +
                        " for user " + username + " exited with non-zero code " +
                        safe_convert::numberToString(result.exitStatus));

      util::debugLog([&]() { return "Create directory stdout: " + result.stdOut + "\n "
                                    "Create directory stderr: " + result.stdErr; });
   }

   // check if the directory exists - if it does, we'll consider this a success
   if (!userOutputPath.exists())
   {
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "Could not create output directory " + userOutputPath.absolutePath() +
                         " for user " + username, ERROR_LOCATION);
   }

   return Success();
}

Error Api::bootstrap()
{
   Error error = loadJobsFromFile();
   if (error)
      return error;

   // prune any jobs that may have expired while the program was not running
   pruneExpiredJobs();

   return Success();
}

Error Api::loadJobsFromFile()
{
   LOG_INFO_MESSAGE("Loading jobs from file...");

   std::vector<FilePath> files;

   Error error = jobsPath_.children(&files);
   if (error)
      return error;

   for (const FilePath& file : files)
   {
      // only look at *.job files
      if (file.absolutePath().find(".job") == std::string::npos)
         continue;

      // read the file contents from disk
      std::string jobJson;
      error = core::readStringFromFile(file, &jobJson, string_utils::LineEndingPosix);
      if (error)
         return error;

      // deserialize the job from json to in-memory object
      json::Value jobObject;
      if (!json::parse(jobJson, &jobObject) || jobObject.type() != json::ObjectType)
      {
         // if we cannot parse the json, we don't consider this a hard failure,
         // but we will log an error to inform the user that something is wrong
         LOG_ERROR_MESSAGE("Could not deserialize job json for file " + file.absolutePath());
         continue;
      }

      JobPtr pJob;
      error = Job::fromJson(jobObject.get_obj(), &pJob);
      if (error)
      {
         LOG_ERROR_MESSAGE("Could not read job json as job object for file " + file.absolutePath());
         continue;
      }

      if (pJob->status == impls::Job::Status::Running)
      {
         // check to make sure this job's process is still running - if not, simply discard it
         if (pJob->pid != boost::none && !core::system::isProcessRunning(pJob->pid.get()))
         {
            util::debugLog([&]() { return "Deleting job data for finished job: " + pJob->id; });

            deleteJobFiles(pJob->lock(), pJob);
            continue;
         }
      }

      saveJob(pJob->lock(), pJob, false);
   }

   LOG_INFO_MESSAGE("Loaded " + safe_convert::numberToString(numJobs()) + " jobs from file");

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
   // attempt to upgrade the weak pointer to a shared pointer
   // if that fails, the instance that requested the callback has been freed, so do nothing
   if (boost::shared_ptr<Api> impl = instance.lock())
   {
      impl->onPruneTimer(ec);
   }
}

void Api::onPruneTimer(const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   pruneExpiredJobs();

   restartPruneTimer();
}

void Api::pruneExpiredJobs()
{
   boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
   std::vector<JobMap::const_iterator> iters;

   boost::upgrade_lock<boost::shared_mutex> upgradeLock(jobsMutex_);

   // build a list of jobs that should be pruned
   for (JobMap::const_iterator iter = jobs_.begin(); iter != jobs_.end(); ++iter)
   {
      JobPtr job = iter->second;

      if (job->status == impls::Job::Status::Running)
         continue;

      // make sure the last update time has been initialized
      // all code paths dealing with a job should update this value
      BOOST_ASSERT(job->lastUpdateTime != boost::posix_time::not_a_date_time);

      if ((now - job->lastUpdateTime) > jobExpirationTime_)
      {
         // mark this job for deletion
         iters.push_back(iter);
      }
   }

   if (iters.size() == 0)
      return;

   boost::upgrade_to_unique_lock<boost::shared_mutex> uniqueLock(upgradeLock);

   // prune the expired jobs that met the pruning criteria
   for (const auto& iter : iters)
   {
      JobPtr pJob = iter->second;

      util::debugLog([&]() { return "Pruning job " + pJob->id; });

      // erase job files
      deleteJobFiles(pJob->lock(), pJob);

      // erase from memory
      jobs_.erase(iter);
   }
}

std::string Api::generateId() const
{
   // generate random bytes
   std::vector<unsigned char> random;
   crypto::random(16, &random);

   // turn them into a base-64 encoded string
   std::string id;
   crypto::base64Encode(random, &id);

   // since job ids make up part of job filenames, change the base-64 '/' character
   // to something that is more filesystem friendly
   boost::replace_all(id, "/", "-");

   return id;
}

void Api::setLastUpdateTime(const boost::unique_lock<rstudio_boost::mutex> &jobLock, JobPtr pJob)
{
   // assert that job lock is held - the job lock MUST be acquired before calling this method
   // otherwise, the job could be edited in-memory while attempting to be stored
   BOOST_ASSERT(jobLock.owns_lock());

   pJob->lastUpdateTime = boost::posix_time::microsec_clock::universal_time();
}

void Api::getClusterInfo(boost::shared_ptr<ClusterInfoRequest> request)
{
   json::Array configParams;
   configParams.push_back(JobConfig("pamProfile", "string").toJson());
   configParams.push_back(JobConfig("encryptedPassword", "string").toJson());

   ClusterInfoResponse response(request->requestId, nextResponseId(), false, json::Array(),
                                configParams, json::Array());
   comms_->sendResponse(response);
}

void Api::submitJob(boost::shared_ptr<SubmitJobRequest> request)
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

   // assign a unique id to the job
   pJob->id = generateId();

   // set the submission time of the job
   pJob->submissionTime = boost::posix_time::microsec_clock::universal_time();

   // get username to run the job as
   std::string username = request->username;

   // if auth is turned off or the request was sent by a super user, request username will be "*"
   // in that case, we need to turn to the json payload to determine what user to launch the process as
   if (username == "*")
      username = pJob->user;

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

   // build process callbacks
   ProcessCallbacks callbacks;
   callbacks.onExit = [=](int exitCode)
   {
      // acquire write access to the job
      boost::unique_lock<boost::mutex> lock = pJob->lock();

      spawner::util::debugLog([=]() {
         std::string jobId = safe_convert::numberToString(pJob->id);
         std::string jobPid = safe_convert::numberToString(pJob->pid);
         std::string jobExitCode = safe_convert::numberToString(exitCode);
         return "Job " + jobId + " (pid " + jobPid + ") exited with code " + jobExitCode;
      });

      // mark this job as exited
      pJob->exitCode = exitCode;
      pJob->status = impls::Job::Status::Finished;
      setLastUpdateTime(lock, pJob);

      writeJobToFile(lock, pJob);
   };

   callbacks.onStderr = [=](ProcessOperations&, const std::string& output)
   {
      spawner::util::debugLog([=]() {return output;});
   };

   std::string command = !pJob->command.empty() ? pJob->command : pJob->exe;
   const std::vector<std::string>& jobArgs = pJob->args;
   const std::string& workingDirectory = pJob->workingDirectory;
   const std::vector<Mount>& mounts = pJob->mounts;

   boost::array<FilePath, 2> outputPaths = getJobOutputPaths(pJob);
   FilePath stdoutFile = outputPaths[0];
   FilePath stderrFile = outputPaths[1];

   // extract additional config options
   std::string pamProfile;
   pJob->getJobConfig("pamProfile", &pamProfile);

   std::string decryptedPassword;
   std::string encryptedPassword;
   if (pJob->getJobConfig("encryptedPassword", &encryptedPassword) &&!pamProfile.empty())
   {
      // ensure that an initialization vector was supplied with the
      // request for additional security - the IV will prevent same passwords
      // from being detected if someone is eavesdropping on these requests
      std::string iv;
      if (!pJob->getJobConfig("initializationVetor", &iv))
      {
         comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                            ResponseError::InvalidRequest, "initializationVector required"));
         return;
      }

      if (iv.length() < 8)
      {
         comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                            ResponseError::InvalidRequest, "initializationVector too small "
                                            "- must be at least 8 bytes"));
         return;
      }

      // attempt to decrypt the password to forward on to rsandbox
      Error error = crypto::decryptBase64EncodedString(encryptedPassword, http::secure_cookie::getKey(),
                                                       iv, &decryptedPassword);
      if (error)
      {
         comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                            ResponseError::InvalidRequest, "Password or initializationVector"
                                            " format is invalid"));
         return;
      }
   }

   // lock the job here to ensure that we are able to save its initial state
   // before updates are made (such as if the job exits)
   boost::unique_lock<boost::mutex> lock = pJob->lock();
   boost::shared_ptr<AsioAsyncChildProcess> child;
   error = ProcessSpawner::runCommandAsync(supervisor_, command, jobArgs, username, stdoutFile.absolutePath(),
                                           stderrFile.absolutePath(), workingDirectory, pamProfile,
                                           decryptedPassword, mounts, callbacks, &child);
   if (error)
   {
      LOG_ERROR(error);

      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::UnknownError, "Could not launch process"));
      return;
   }

   // set running status
   pJob->pid = child->pid();
   pJob->status = impls::Job::Status::Running;
   setLastUpdateTime(lock, pJob);

   // save initial job state
   saveJob(lock, pJob);
   lock.unlock();

   // send job state to client
   json::Object outJobJson = pJob->toJson();
   comms_->sendResponse(JobStateResponse(requestId, nextResponseId(), outJobJson));
}

void Api::getJobState(boost::shared_ptr<JobStateRequest> request)
{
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

   // check username
   const std::string& user = request->username;
   bool superUser = user == "*";

   // determine which job the user wants an update for
   // this can either be a single job or all jobs (*)
   const std::string& jobId = request->jobId;
   bool allJobs = jobId == "*";

   std::vector<JobPtr> jobs;

   if (allJobs)
   {
      // copy the map to a temporary - this is done for maximum speed
      // since job state requests could be frequent
      // this allows us to perform expensive comparisons on the map copy instead of keeping
      // map locked, preventing new jobs from being submitted
      boost::shared_lock<boost::shared_mutex> lock(jobsMutex_);
      JobMap mapCopy = jobs_;
      lock.unlock();

      for (JobMap::const_iterator iter = mapCopy.begin(); iter != mapCopy.end(); ++iter)
      {
         const JobPtr& job = iter->second;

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

            jobs.push_back(job);
         }
      }
   }
   else
   {
      boost::shared_lock<boost::shared_mutex> lock(jobsMutex_);
      JobMap::const_iterator iter = jobs_.find(jobId);
      lock.unlock();

      if (iter == jobs_.end())
      {
         comms_->sendResponse(ErrorResponse(request->requestId, nextResponseId(),
                                            ResponseError::JobNotFound,
                                            "Job not found"));
         return;
      }

      jobs.push_back(iter->second);
   }

   // convert jobs to json array and send response
   json::Array jobsJson;
   for (const JobPtr& job : jobs)
   {
      boost::unique_lock<boost::mutex> lock = job->lock();
      jobsJson.push_back(job->toJson());
   }

   comms_->sendResponse(JobStateResponse(request->requestId, nextResponseId(), jobsJson));
}

void Api::getJobStatus(boost::shared_ptr<JobStatusRequest> request)
{

}

void Api::controlJob(boost::shared_ptr<JobControlRequest> request)
{

}

template <typename T>
void Api::cancelStream(uint64_t requestId, const std::string& jobId,
                       boost::shared_mutex& streamMutex, std::map<std::string, boost::shared_ptr<T>>& streamMap)
{
   std::string streamKey = getStreamKey<T>(requestId, jobId);

   boost::shared_lock<boost::shared_mutex> lock(streamMutex);
   const auto iter = streamMap.find(streamKey);
   lock.unlock();

   if (iter == streamMap.end())
      return; // no stream active - do nothing

   // remove this request id from the stream
   // once the amount of streams listeners goes to 0, our cleanup callback will be invoked
   // so we can free the stream object
   bool empty = iter->second->removeRequestId(requestId);
   if (empty)
   {
      // no one is subscribed to the stream anymore - free it
      logStreamFree<T>(jobId);

      boost::unique_lock<boost::shared_mutex> uniqueLock(streamMutex);
      streamMap.erase(streamKey);
   }
}

template <typename T>
std::string Api::getStreamKey(uint64_t requestId, const std::string& jobId)
{
   return jobId;
}

template <>
std::string Api::getStreamKey<OutputStream>(uint64_t requestId, const std::string& jobId)
{
   std::string mapKey = safe_convert::numberToString(requestId) + "." + jobId;
   return mapKey;
}

template <typename T>
void Api::logStreamFree(const std::string& jobId)
{
   util::debugLog([&]() { return "Final subscriber of unknown stream for job " + jobId +
                                 " has disconnected - freeing stream"; });
}

template <>
void Api::logStreamFree<ResourceUtilizationStream>(const std::string& jobId)
{
   util::debugLog([&]() { return "Final subscriber of resource utilization stream for job " + jobId +
                                 " has disconnected - freeing stream"; });
}

template <>
void Api::logStreamFree<OutputStream>(const std::string& jobId)
{
   util::debugLog([&]() { return "Final subscriber of output stream for job " + jobId +
                                 " has disconnected - freeing stream"; });
}

bool Api::authUserForJob(uint64_t requestId, const std::string& username,
                         const std::string& jobId, JobPtr* ppJob)
{
   boost::shared_lock<boost::shared_mutex> lock(jobsMutex_);
   JobMap::const_iterator iter = jobs_.find(jobId);
   lock.unlock();

   if (iter == jobs_.end() || (username != "*" && username != iter->second->user))
   {
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::JobNotFound,
                                         "Job not found"));
      return false;
   }

   *ppJob = iter->second;
   return true;
}

void Api::getJobOutput(boost::shared_ptr<JobOutputRequest> request)
{
   const std::string& username = request->username;
   const std::string& jobId = request->jobId;
   const std::string& outputType = request->outputType;
   bool cancel = request->cancel;

   // stop the existing output stream (if any)
   if (cancel)
   {
      cancelStream<OutputStream>(request->requestId, jobId, outputStreamsMutex_, outputStreams_);
      return;
   }

   // check to make sure the requested job exists and that the user has access to it
   JobPtr pJob;
   if (!authUserForJob(request->requestId, username, jobId, &pJob))
      return;

   // user has access to check this job's output
   // get the file paths of the job's output, specifying an empty path if it should be filtered out
   // based on outputType parameter in the request
   boost::array<FilePath, 2> outputPaths = getJobOutputPaths(pJob);
   FilePath stdout = (outputType.empty() || outputType == "stdout" || outputType == "both") ?
            outputPaths.at(0) : FilePath();
   FilePath stderr = (outputType.empty() || outputType == "stderr" || outputType == "both") ?
            outputPaths.at(1) : FilePath();

   // create a new stream
   boost::shared_ptr<OutputStream> stream(
            new OutputStream(supervisor_, pJob->user, outputPaths.at(0), outputPaths.at(1),
                             boost::bind(&Api::onOutputDataCallback,
                                         boost::weak_ptr<Api>(shared_from_this()),
                                         request->requestId, jobId, _1, _2),
                             boost::bind(&Api::onOutputErrorCallback,
                                         boost::weak_ptr<Api>(shared_from_this()),
                                         request->requestId)));

   // attempt to start the stream
   Error error = stream->init();
   if (error)
   {
      LOG_ERROR(error);
      sendJobOutputNotFoundError(request->requestId);
      return;
   }

   // successfully created and initialized stream - save it
   boost::unique_lock<boost::shared_mutex> lock(outputStreamsMutex_);
   outputStreams_.insert({getStreamKey<OutputStream>(request->requestId, jobId), stream});
}

void Api::sendJobOutputNotFoundError(uint64_t requestId)
{
   comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                      ResponseError::JobOutputNotFound,
                                      "The job output could not be found"));
}

void Api::onOutputDataCallback(boost::weak_ptr<Api> weak, uint64_t requestId, const std::string& jobId,
                               json::Object& outputObj, bool complete)
{
   // only ivoke instance method if instance has not been freed
   if (boost::shared_ptr<Api> instance = weak.lock())
   {
      instance->onOutputData(requestId, jobId, outputObj, complete);
   }
}

void Api::onOutputData(uint64_t requestId, const std::string& jobId, json::Object& outputObj, bool complete)
{
   // create an output response and send it to the framework
   JobOutputResponse response(requestId, nextResponseId(), outputObj, complete);
   comms_->sendResponse(response);

   // if the stream is complete, remove it from the stream collection
   if (complete)
   {
      util::debugLog([&]() { return "Output stream for job " + jobId +
                             " has completed - freeing stream"; });

      std::string mapKey = getStreamKey<OutputStream>(requestId, jobId);
      boost::unique_lock<boost::shared_mutex> lock(outputStreamsMutex_);
      outputStreams_.erase(mapKey);
   }
}

void Api::onOutputErrorCallback(boost::weak_ptr<Api> weak, uint64_t requestId)
{
   // only ivoke instance method if instance has not been freed
   if (boost::shared_ptr<Api> instance = weak.lock())
   {
      // error means the output could not be found - let user know
      instance->sendJobOutputNotFoundError(requestId);
   }
}
void Api::getJobResourceUtilization(boost::shared_ptr<JobResourceUtilizationRequest> request)
{
   const std::string& username = request->username;
   const std::string& jobId = request->jobId;
   bool cancel = request->cancel;

   // stop the existing resource stream (if any)
   if (cancel)
   {
      cancelStream<ResourceUtilizationStream>(request->requestId, jobId,
                                              resourceStreamsMutex_, resourceStreams_);
      return;
   }

   // check to make sure the requested job exists and that the user has access to it
   JobPtr pJob;
   if (!authUserForJob(request->requestId, username, jobId, &pJob))
      return;

   // user has access to check this jobs' resource utilization
   // check to see if a resource stream already exists for this job
   // if so, just tack this request on the existing stream
   // otherwise, create a new one entirely

   // grab exclusive access to the stream mutex to ensure that
   // it is impossible for a new stream to be created twice
   boost::unique_lock<boost::shared_mutex> uniqueLock(resourceStreamsMutex_);
   ResourceUtilizationStreamMap::iterator streamIter = resourceStreams_.find(jobId);
   if (streamIter == resourceStreams_.end())
   {
      // check to make sure the job is running and has a valid pid before attempting to create the stream
      boost::unique_lock<boost::mutex> jobLock = pJob->lock();
      if (pJob->status != Job::Status::Running || !pJob->pid)
      {
         jobLock.unlock();
         uniqueLock.unlock();

         util::debugLog([&]() { return "Not creating stream for job " + jobId +
                                " - job is not running"; });

         sendJobNotRunningError(request->requestId);

         return;
      }

      util::debugLog([&]() { return "Creating stream for job " + jobId; });

      boost::shared_ptr<ResourceUtilizationStream> stream(
               new ResourceUtilizationStream(pJob->pid.get(), request->requestId, comms_->ioService(),
                                             boost::bind(&Api::onResourceDataCallback,
                                                         boost::weak_ptr<Api>(shared_from_this()),
                                                         request->requestId, jobId, _1, _2, _3)));

      // attempt to start the stream
      Error error = stream->init();
      if (error)
      {
         jobLock.unlock();
         uniqueLock.unlock();

         LOG_ERROR(error);

         sendJobNotRunningError(request->requestId);

         return;
      }

      // successfully created and initialized stream - save it
      std::string mapkey = getStreamKey<ResourceUtilizationStream>(request->requestId, jobId);
      resourceStreams_.insert({mapkey, stream});
   }
   else
   {
      // add request to existing stream
      util::debugLog([&]() { return "Attaching request " + safe_convert::numberToString(request->requestId) +
                             " to existing resource utilization stream"; });

      streamIter->second->addRequestId(request->requestId);
   }
}

void Api::onResourceDataCallback(const boost::weak_ptr<Api>& weak,
                                 uint64_t requestId,
                                 const std::string& jobId,
                                 const std::vector<plugins::StreamSequence>& sequences,
                                 core::json::Object& object, bool complete)
{
   // only ivoke instance method if instance has not been freed
   if (boost::shared_ptr<Api> instance = weak.lock())
   {
      instance->onResourceData(requestId, jobId, sequences, object, complete);
   }
}

void Api::onResourceData(uint64_t requestId, const std::string& jobId,
                         const std::vector<StreamSequence>& sequences,
                         json::Object &object, bool complete)
{
   // create a resource util response and send it to the framework
   JobResourceUtilizationResponse response(nextResponseId(), complete, sequences, object);
   comms_->sendResponse(response);

   // if the stream is complete, remove it from the stream collection
   if (complete)
   {
      util::debugLog([&]() { return "Resource utilization stream for job " + jobId +
                             " has completed (process likely exited) - freeing stream"; });

      std::string mapKey = getStreamKey<ResourceUtilizationStream>(requestId, jobId);
      boost::unique_lock<boost::shared_mutex> lock(resourceStreamsMutex_);
      resourceStreams_.erase(mapKey);
   }
}

void Api::sendJobNotRunningError(uint64_t requestId)
{
   comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                      ResponseError::JobNotRunning,
                                      "The job is not currently running"));
}

FilePath Api::getJobFilePath(JobPtr pJob) const
{
   std::string filename = pJob->id + ".job";
   return jobsPath_.childPath(filename);
}

FilePath Api::getJobOutputPath(const std::string& user, const std::string& jobId,
                               const std::string& outputPath, const std::string& suffix)
{
   // note: default output paths are only returned if we are configured to save unspecified output
   if (!outputPath.empty())
      return FilePath(outputPath);
   else if (saveUnspecifiedOutput_)
   {
      Error error = ensureUserOutputDirectory(user);
      if (error)
      {
         LOG_ERROR(error);
         return FilePath();
      }
      else
         return getUserOutputDirectory(user).childPath(jobId + "." + suffix);
   }
   else
      return FilePath();
}

boost::array<FilePath, 2> Api::getJobOutputPaths(JobPtr pJob)
{
   boost::array<FilePath, 2> outputPaths;
   outputPaths[0] = getJobOutputPath(pJob->user, pJob->id, pJob->stdoutFile, "stdout");
   outputPaths[1] = getJobOutputPath(pJob->user, pJob->id, pJob->stderrFile, "stderr");

   return outputPaths;
}

void Api::saveJob(const boost::unique_lock<boost::mutex>& jobLock,
                  JobPtr pJob, bool persist)
{
   // assert that job lock is held - the job lock MUST be acquired before calling this method
   // otherwise, the job could be edited in-memory while attempting to be stored
   BOOST_ASSERT(jobLock.owns_lock());

   // store job in memory
   boost::unique_lock<boost::shared_mutex> lock(jobsMutex_);
   jobs_.insert({pJob->id, pJob});
   lock.unlock();

   if (persist)
   {
      // store job on disk
      writeJobToFile(jobLock, pJob);
   }
}

void Api::writeJobToFile(const boost::unique_lock<boost::mutex>& jobLock, JobPtr pJob)
{
   // assert that job lock is held - the job lock MUST be acquired before calling this method
   // otherwise, the job could be edited in-memory while attempting to be stored
   BOOST_ASSERT(jobLock.owns_lock());

   std::string jsonContents = json::write(pJob->toJson());

   Error error = core::writeStringToFile(getJobFilePath(pJob), jsonContents,
                                         string_utils::LineEndingPosix);
   if (error)
      LOG_ERROR(error);
}

void Api::deleteJobFiles(const boost::unique_lock<rstudio_boost::mutex> &jobLock, JobPtr pJob)
{
   // assert that job lock is held - the job lock MUST be acquired before calling this method
   // otherwise, the job could be edited in-memory while attempting to determine which files to delete
   BOOST_ASSERT(jobLock.owns_lock());

   util::debugLog([&]() { return "Deleting job files for job: " + pJob->id; });

   FilePath jobFile(getJobFilePath(pJob));
   Error error = jobFile.removeIfExists();
   if (error)
      LOG_ERROR(error);

   boost::array<FilePath, 2> outputPaths = getJobOutputPaths(pJob);

   deleteJobOutputFile(pJob->user, FilePath(outputPaths[0]));
   deleteJobOutputFile(pJob->user, FilePath(outputPaths[1]));
}

void Api::deleteJobOutputFile(const std::string& user, const FilePath& outputFile)
{
   // only delete output files if they were automatically created by us
   // this only happens if the configuration setting is enabled and the job creator
   // does not specify output paths
   // we can determine this is the case because the output will be stored underneath our output path
   if (!outputFile.empty())
   {
      if (outputFile.isWithin(outputPath_))
      {
         util::debugLog([&]() { return "Deleting job file: " + outputFile.absolutePath(); });

         // spawn a process impersonating the user to remove the file
         ProcessResult result;
         Error error = ProcessSpawner::runCommand("rm -f " + outputFile.absolutePath(),
                                                  user, &result);
         if (error)
         {
            LOG_ERROR_MESSAGE("Could not delete output file " + outputFile.absolutePath());
            LOG_ERROR(error);
            return;
         }

         if (result.exitStatus != 0)
         {
            LOG_ERROR_MESSAGE("Deleting output file " + outputFile.absolutePath() +
                              " exited with non-zero code " +
                              safe_convert::numberToString(result.exitStatus));

            util::debugLog([&]() { return "Delete output file stdout: " + result.stdOut + "\n "
                                          "Delete output file stderr: " + result.stdErr; });
         }

         // check if the file exists - if it does, we'll consider it an error
         if (outputFile.exists())
         {
            LOG_ERROR(systemError(boost::system::errc::permission_denied,
                                  "Could not delete output file " + outputFile.absolutePath(),
                                  ERROR_LOCATION));
         }
      }
   }
}

size_t Api::numJobs() const
{
   boost::shared_lock<boost::shared_mutex> lock(jobsMutex_);
   return jobs_.size();
}

} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio
