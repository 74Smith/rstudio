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
#include <boost/make_shared.hpp>

#include <core/Algorithm.hpp>
#include <core/DateTime.hpp>
#include <core/http/SecureCookie.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>
#include <core/SafeConvert.hpp>
#include <core/StringUtils.hpp>
#include <core/system/Crypto.hpp>

#include <spawner/Util.hpp>

#include "Api.hpp"
#include "ProcessSpawning.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

using namespace core;
using namespace core::system;
using namespace plugins;

namespace {

bool isJobRunning(const JobPtr& pJob)
{
   ProcessInfo info;
   Error error = core::system::processInfo(pJob->pid.get(), &info);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   return info.exe == "sh";
}

// generate a random uid that is filesystem/path friendly
std::string generateId()
{
   // generate random bytes
   std::vector<unsigned char> random;
   core::system::crypto::random(16, &random);

   // turn them into a base-64 encoded string
   std::string id;
   core::system::crypto::base64Encode(random, &id);

   // since job ids make up part of job filenames, change the base-64 '/' character
   // to something that is more filesystem friendly
   boost::replace_all(id, "/", "-");

   return id;
}

class MountValidationVisitor : public boost::static_visitor<Error>
{
public:
   Error operator()(const HostMount& mount) const
   {
      return Success();
   }

   Error operator()(const NfsMount& mount) const
   {
      Error paramError(json::errc::ParamInvalid, ERROR_LOCATION);
      paramError.addProperty("description",
                             "NfsMount type not supported");
      return paramError;
   }
};

} // anonymous namespace

Api::Api(const FilePath& scratchPath,
         bool saveUnspecifiedOutput,
         const boost::posix_time::time_duration& jobExpirationTime,
         const boost::posix_time::time_duration& jobPruneCheckTime,
         boost::shared_ptr<IFrameworkCommunicator> comms,
         core::system::AsioProcessSupervisor& supervisor) :
   ApiBase(comms),
   fileUtils_(scratchPath, saveUnspecifiedOutput),
   jobExpirationTime_(jobExpirationTime), jobPruneCheckTime_(jobPruneCheckTime),
   comms_(comms), supervisor_(supervisor)
{
}

Error Api::init()
{
   Error error = ApiBase::init();
   if (error)
      return error;

   error = populateHost();
   if (error)
      return error;

   error = populateIpAddresses();
   if (error)
      return error;

   error = fileUtils_.init();
   if (error)
      return error;

   error = bootstrap();
   if (error)
      return error;

   // create job status notifier
   notifier_.reset(new JobStatusNotifier(boost::bind(&FileUtils::writeJobToFile, &fileUtils_, _1, _2)));

   // create job status stream
   jobStatusStream_.reset(new JobStatusStream(notifier_,
                                              boost::bind(&Api::onJobStatusDataCallback,
                                                          boost::weak_ptr<Api>(shared_from_this()),
                                                          _1, _2)));
   jobStatusStream_->initialize();

   restartPruneTimer();

   return Success();
}

Error Api::populateHost()
{
   char hostname[HOST_NAME_MAX + 1];

   int res = gethostname(hostname, HOST_NAME_MAX + 1);
   if (res != 0)
      return systemError(errno, ERROR_LOCATION);

   hostname_ = std::string(hostname);
   return Success();
}

Error Api::populateIpAddresses()
{
   std::vector<IpAddress> addrs;
   Error error = core::system::ipAddresses(&addrs, true);
   if (error)
      return error;

   // copy addresses to ip address list
   for (const IpAddress& addr : addrs)
   {
      // remove loop-back and link local addresses
      if (addr.addr.find("127") != 0 &&
          addr.addr.find("::1") != 0 &&
          addr.addr.find("%") == std::string::npos)
      {
         ipAddresses_.push_back(addr.addr);
      }
   }

   return Success();
}

Error Api::bootstrap()
{
   // load jobs from file
   std::vector<JobPtr> jobs;
   Error error = fileUtils_.loadJobsFromFile(&jobs);
   if (error)
      return error;

   // save jobs in memory
   for (const JobPtr& pJob : jobs)
   {
      if (pJob->status == impls::Job::Status::Running)
      {
         if (pJob->pid != boost::none)
         {
            // check to make sure this job's process is still running
            if (!isJobRunning(pJob))
            {
               // changed state to Finished since process is complete
               util::debugLog([&]() { return "Marking no longer running job finished: " + pJob->id; });
               pJob->status = impls::Job::Status::Finished;
            }
            else
            {
               // job is still running - kill it
               // we have to do this because we cannot reattach to the process
               // without much ptrace hacking effort and we have presumably already lost output
               error = process_spawning::killProcess(pJob->pid.get(), pJob->user, SIGKILL);
               if (error)
               {
                  LOG_ERROR(error);
                  continue;
               }

               pJob->status = impls::Job::Status::Killed;
            }
         }
      }

      saveJob(pJob->lock(), pJob, true);
   }

   // prune any jobs that may have expired while the program was not running
   pruneExpiredJobs();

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
      fileUtils_.deleteJobFiles(pJob->lock(), pJob);

      // erase from memory
      jobs_.erase(iter);
   }
}

void Api::setLastUpdateTime(const boost::unique_lock<rstudio_boost::mutex> &jobLock, JobPtr pJob)
{
   // assert that job lock is held - the job lock MUST be acquired before calling this method
   // otherwise, the job could be edited in-memory while attempting to be stored
   BOOST_ASSERT(jobLock.owns_lock());

   pJob->lastUpdateTime = boost::posix_time::microsec_clock::universal_time();
}

void Api::startProcessWatchTimer(const JobPtr& pJob,
                                 int count)
{
   // define a maximum amount of tries for this operation
   // if we reach the maximum, something is wrong
   if (count > 100)
   {
      std::string message = "Job " + pJob->id +
            " did not transition to running state within a reasonable time." +
            " Canceling timer.";
      LOG_ERROR_MESSAGE(message);
      return;
   }

   // calculate expiry time using exponential back-off, capping at 5 seconds
   boost::posix_time::milliseconds expiryTime((count > 5) ? 5000 : ::pow(2, count) * 100);

   boost::shared_ptr<boost::asio::deadline_timer> pTimer =
         boost::make_shared<boost::asio::deadline_timer>(comms_->ioService());
   pTimer->expires_from_now(expiryTime);
   pTimer->async_wait(boost::bind(&Api::onProcessWatchTimerCallback,
                                  boost::weak_ptr<Api>(shared_from_this()),
                                  pTimer,
                                  count,
                                  boost::asio::placeholders::error,
                                  boost::weak_ptr<Job>(pJob)));
}

void Api::onProcessWatchTimerCallback(const boost::weak_ptr<Api>& weak,
                                      const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                                      int count,
                                      const boost::system::error_code& ec,
                                      const boost::weak_ptr<Job>& pWeakJob)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   // attempt to upgrade the weak ptr to shared ptr to ensure
   // API object is still alive
   if (boost::shared_ptr<Api> instance = weak.lock())
   {
      // only invoke the timer callback if the job object still exists
      // this should never be the case, but we do this for safety
      if (JobPtr pJob = pWeakJob.lock())
         instance->onProcessWatchTimer(pTimer, count, pJob);
   }
}

void Api::onProcessWatchTimer(const boost::shared_ptr<boost::asio::deadline_timer>& pTimer,
                              int count,
                              const JobPtr& pJob)
{
   // lock the job while we access and potentially modify it
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   // bail out if the job either finished already or was killed
   if (pJob->status == Job::Status::Finished ||
       pJob->status == Job::Status::Killed)
   {
      return;
   }

   // fetch process info for the job's pid
   ProcessInfo info;
   Error error = core::system::processInfo(pJob->pid.get(), &info);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   // the process has started running when the executable is no longer rsandbox
   if (info.exe != "rsandbox")
   {
      notifier_->updateJobStatus(jobLock, pJob, Job::Status::Running);
      return;
   }

   // if the process is still not running, reschedule this timer on an increasingly long
   // interval (exponential back-off)
   startProcessWatchTimer(pJob, ++count);
}

void Api::getClusterInfo(uint64_t requestId)
{
   json::Array configParams;
   configParams.push_back(JobConfig("pamProfile", "string").toJson());
   configParams.push_back(JobConfig("encryptedPassword", "string").toJson());

   ClusterInfoResponse response(requestId, nextResponseId(), false, json::Array(),
                                configParams, json::Array());
   comms_->sendResponse(response);
}

void Api::submitJob(uint64_t requestId, JobPtr pJob)
{
   // assign a unique id to the job
   pJob->id = generateId();

   // set the submission time of the job
   pJob->submissionTime = boost::posix_time::microsec_clock::universal_time();

   // set the host that the job will be running on
   pJob->host = hostname_;

   // read necessary job fields to spawn the process
   bool isShellCommand = !pJob->command.empty();
   std::string command = isShellCommand ? pJob->command : pJob->exe;
   const std::vector<std::string>& jobArgs = pJob->args;
   const std::string& stdin = pJob->stdin;
   const std::vector<std::pair<std::string, std::string> >& environment = pJob->environment;
   const std::string& workingDirectory = pJob->workingDirectory;
   const std::vector<Mount>& mounts = pJob->mounts;

   // validate mounts
   for (const Mount& mount : mounts)
   {
      Error error = boost::apply_visitor(MountValidationVisitor(), mount.mount);
      if (error)
      {
         std::string json = json::write(mount.toJson());
         comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                            ResponseError::InvalidRequest,
                                            "Invalid mount: " + json + " - " +
                                            error.getProperty("description")));
         return;
      }
   }

   // get job output paths
   boost::array<FilePath, 2> outputPaths = fileUtils_.getJobOutputPaths(pJob);
   FilePath stdoutFile = outputPaths[0];
   FilePath stderrFile = outputPaths[1];

   // extract additional (optional) config options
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
      if (!pJob->getJobConfig("initializationVector", &iv))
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

   // build process callbacks
   boost::weak_ptr<JobStatusNotifier> notifier(notifier_);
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

      bool wasKilled = pJob->status == Job::Status::Killed;

      // only update the status if the job was not explicitly killed
      // in that case, listeners have already been notified
      if (!wasKilled)
      {
         // work off a weak ptr for the notifier so it can actually be freed when the api is destructed
         // otherwise, using the shared ptr directly would prevent the notifier from being freed as a strong
         // reference would be contained by any child jobs
         if (JobStatusNotifierPtr instance = notifier.lock())
            notifier_->updateJobStatus(lock, pJob, Job::Status::Finished);
      }
      else
      {
         // we are not notifying since the job status did not update
         // do persistence ourselves - normally notifier would take care of this for us
         setLastUpdateTime(lock, pJob);
         fileUtils_.writeJobToFile(lock, pJob);
      }
   };

   callbacks.onStderr = [=](ProcessOperations&, const std::string& output)
   {
      spawner::util::debugLog([=]() {return output;});
   };

   // lock the job here to ensure that we are able to save its initial state
   // before updates are made (such as if the job exits) - also capture the update time
   // to ensure that the running job status is overwritten properly if it exits immediately
   boost::unique_lock<boost::mutex> lock = pJob->lock();
   boost::posix_time::ptime invocationTime = boost::posix_time::microsec_clock::universal_time();

   boost::shared_ptr<AsioAsyncChildProcess> child;
   Error error = process_spawning::runCommandAsync(supervisor_, isShellCommand, command, jobArgs,
                                                   stdin, environment, pJob->user,
                                                   stdoutFile.absolutePath(), stderrFile.absolutePath(),
                                                   workingDirectory, pamProfile, decryptedPassword,
                                                   mounts, callbacks, &child);
   if (error)
   {
      LOG_ERROR(error);

      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::UnknownError, "Could not launch process"));
      return;
   }

   // set initial running status
   pJob->pid = child->pid();

   // save job in memory
   saveJob(lock, pJob, false);

   // notify listeners that this new job has been started
   notifier_->updateJobStatus(lock, pJob, Job::Status::Pending, true, invocationTime);

   // start timer to poll created process to determine when it has actually started
   // this is necessary because the desired process executes sometime in the future after
   // rsandbox is launched - rsandbox executes a lot of logic, including PAM initialization
   // which is very expensive, so we cannot say the process is running until the executable
   // has been changed from rsandbox to the desired target
   startProcessWatchTimer(pJob);

   json::Object outJobJson  = pJob->toJson();
   lock.unlock();

   // send job state to client
   comms_->sendResponse(JobStateResponse(requestId, nextResponseId(), outJobJson));
}

void Api::getJobState(uint64_t requestId,
                      const std::string& user,
                      const std::string& jobId,
                      const boost::posix_time::ptime& startTime,
                      const boost::posix_time::ptime& endTime,
                      const boost::optional<std::string>& optionalStatus,
                      const boost::optional<std::vector<std::string> >& optionalTags)
{  
   std::vector<JobPtr> jobs;

   bool superUser = user == "*";
   bool allJobs = jobId == "*";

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

            // filter out job if it does not match all requested tags
            if (optionalTags)
            {
               if (!job->matchesTags(optionalTags.get()))
               {
                  continue;
               }
            }

            // filter out jobs that don't match required status
            if (optionalStatus)
            {
               if (!boost::iequals(job->status, optionalStatus.get()))
               {
                  continue;
               }
            }

            jobs.push_back(job);
         }
      }
   }
   else
   {
      // check to make sure the requested job exists and that the user has access to it
      JobPtr pJob;
      if (!authUserForJob(requestId, user, jobId, &pJob))
         return;

      jobs.push_back(pJob);
   }

   // convert jobs to json array and send response
   json::Array jobsJson;
   for (const JobPtr& job : jobs)
   {
      boost::unique_lock<boost::mutex> lock = job->lock();
      jobsJson.push_back(job->toJson());
   }

   comms_->sendResponse(JobStateResponse(requestId, nextResponseId(), jobsJson));
}

void Api::startJobStatusStream(uint64_t requestId,
                               const std::string& username,
                               const std::string& jobId)
{
   // check to make sure the requested job exists and that the user has access to it
   if (jobId != "*")
   {
      JobPtr pJob;
      if (!authUserForJob(requestId, username, jobId, &pJob))
         return;
   }

   jobStatusStream_->addRequestId(requestId, username, jobId);
}

void Api::cancelJobStatusStream(uint64_t requestId,
                                const std::string& jobId)
{
   jobStatusStream_->removeRequestId(requestId);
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

   // ensure the job has a pid
   if (!pJob->pid)
   {
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::JobControlFailure,
                                         "Job pid unknown"));
      return;
   }

   // get pid of job to control
   pid_t pid = pJob->pid.get();

   // perform control operation if the job is in the correct state
   Error error;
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

         error = process_spawning::killProcess(pid, pJob->user, SIGSTOP);
         if (!error)
            notifier_->updateJobStatus(jobLock, pJob, Job::Status::Suspended);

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

         error = process_spawning::killProcess(pid, pJob->user, SIGTERM);

         // do not update the job status here - when it exits it will be updated
         break;
      }
      case JobOperation::Kill:
      {
         if (pJob->status != Job::Status::Running && pJob->status != Job::Status::Suspended)
         {
            comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                               ResponseError::InvalidJobState,
                                               "Job must be running or suspended to kill it"));
            return;
         }

         error = process_spawning::killProcess(pid, pJob->user, SIGKILL);
         if (!error)
            notifier_->updateJobStatus(jobLock, pJob, Job::Status::Killed);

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

         error = process_spawning::killProcess(pid, pJob->user, SIGCONT);
         if (!error)
            notifier_->updateJobStatus(jobLock, pJob, Job::Status::Running);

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

   if (error)
   {
      LOG_ERROR(error);
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::JobControlFailure,
                                         "Failed to change job state"));
      return;
   }

   comms_->sendResponse(JobControlResponse(requestId, nextResponseId(),
                                           "Job command completed successfully", true));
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
void Api::logStreamFree<LocalResourceUtilizationStream>(const std::string& jobId)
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

   if (iter == jobs_.end() || !iter->second->userCanAccess(username))
   {
      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::JobNotFound,
                                         "Job not found"));
      return false;
   }

   *ppJob = iter->second;
   return true;
}

void Api::startJobOutputStream(uint64_t requestId,
                               const std::string& username,
                               const std::string& jobId,
                               int outputType)
{
   // check to make sure the requested job exists and that the user has access to it
   JobPtr pJob;
   if (!authUserForJob(requestId, username, jobId, &pJob))
      return;

   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   // user has access to check this job's output
   // get the file paths of the job's output, specifying an empty path if it should be filtered out
   // based on outputType parameter
   boost::array<FilePath, 2> outputPaths = fileUtils_.getJobOutputPaths(pJob);
   FilePath stdout = (outputType == JobOutputType::Stdout || outputType == JobOutputType::Both) ?
            outputPaths.at(0) : FilePath();
   FilePath stderr = (outputType == JobOutputType::Stderr || outputType == JobOutputType::Both) ?
            outputPaths.at(1) : FilePath();

   // only stream output updates if the job is not in a terminal state
   // if stream is false, the output stream will only flush the existing job output and then stop
   bool streamingMode = (pJob->status != Job::Status::Finished && pJob->status != Job::Status::Killed);

   // create a new stream
   boost::shared_ptr<OutputStream> stream(
            new OutputStream(supervisor_, streamingMode, pJob->user, stdout, stderr,
                             boost::bind(&Api::onOutputDataCallback,
                                         boost::weak_ptr<Api>(shared_from_this()),
                                         requestId, jobId, _1, _2),
                             boost::bind(&Api::onOutputErrorCallback,
                                         boost::weak_ptr<Api>(shared_from_this()),
                                         requestId)));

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

   if (streamingMode)
   {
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
                  job->status == Job::Status::Killed)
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
}

void Api::cancelJobOutputStream(uint64_t requestId,
                                const std::string& jobId)
{
   cancelStream<OutputStream>(requestId, jobId, outputStreamsMutex_, outputStreams_);

   // destroy pending job status stream handle for this particular stream (if any)
   // which will cause this destroyed stream to stop listening for status updates
   boost::unique_lock<boost::shared_mutex> lock(outputStreamsMutex_);
   outputStreamHandles_.erase(getStreamKey<OutputStream>(requestId, jobId));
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

void Api::startJobResourceUtilizationStream(uint64_t requestId,
                                            const std::string& username,
                                            const std::string& jobId)
{
   // check to make sure the requested job exists and that the user has access to it
   JobPtr pJob;
   if (!authUserForJob(requestId, username, jobId, &pJob))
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

         sendJobNotRunningError(requestId);

         return;
      }

      util::debugLog([&]() { return "Creating stream for job " + jobId; });

      boost::shared_ptr<LocalResourceUtilizationStream> stream(
               new LocalResourceUtilizationStream(pJob->pid.get(), requestId, comms_->ioService(),
                                                  boost::bind(&Api::onResourceDataCallback,
                                                              boost::weak_ptr<Api>(shared_from_this()),
                                                              requestId, jobId, _1, _2, _3)));

      // attempt to start the stream
      Error error = stream->init();
      if (error)
      {
         jobLock.unlock();
         uniqueLock.unlock();

         LOG_ERROR(error);

         sendJobNotRunningError(requestId);

         return;
      }

      // successfully created and initialized stream - save it
      std::string mapkey = getStreamKey<LocalResourceUtilizationStream>(requestId, jobId);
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

void Api::cancelJobResourceUtilizationStream(uint64_t requestId,
                                             const std::string& jobId)
{
   cancelStream<LocalResourceUtilizationStream>(requestId, jobId,
                                                resourceStreamsMutex_, resourceStreams_);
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

      std::string mapKey = getStreamKey<LocalResourceUtilizationStream>(requestId, jobId);
      boost::unique_lock<boost::shared_mutex> lock(resourceStreamsMutex_);
      resourceStreams_.erase(mapKey);
   }
}

void Api::getJobNetwork(uint64_t requestId,
                        const std::string& username,
                        const std::string& jobId)
{
   // simply return the cached network info for every job
   // since the local spawner has only one node, the node executing this code!
   JobNetworkResponse response(requestId, nextResponseId(), hostname_, ipAddresses_);
   comms_->sendResponse(response);
}

void Api::sendJobNotRunningError(uint64_t requestId)
{
   comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                      ResponseError::JobNotRunning,
                                      "The job is not currently running"));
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
      fileUtils_.writeJobToFile(jobLock, pJob);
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
