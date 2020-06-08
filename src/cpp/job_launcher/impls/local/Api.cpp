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
#include <boost/make_shared.hpp>

#include <core/Algorithm.hpp>
#include <core/DateTime.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/StringUtils.hpp>
#include <core/Thread.hpp>

#include <core/system/Crypto.hpp>

#include <server_core/http/SecureCookie.hpp>

#include <impls/FileOutputStream.hpp>
#include <impls/ProcessSpawning.hpp>

#include <launcher/Util.hpp>

#include "LocalResourceUtilizationStream.hpp"
#include "ProxiedOutputStream.hpp"
#include "ProxiedResourceUtilizationStream.hpp"

namespace rstudio {
namespace job_launcher {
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
      return false;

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

class MountPathVisitor : public boost::static_visitor<FilePath>
{
public:
   FilePath operator()(const HostMount& mount) const
   {
      return FilePath(mount.path);
   }

   FilePath operator()(const NfsMount& mount) const
   {
      return FilePath(mount.path);
   }

   FilePath operator()(const CephFsMount& mount) const
   {
      return FilePath();
   }

   FilePath operator()(const GlusterFsMount& mount) const
   {
      return FilePath();
   }

   FilePath operator()(const AzureFileMount& mount) const
   {
      return FilePath();
   }

   FilePath operator()(const PassthroughMount& mount) const
   {
      return FilePath();
   }
};

void convertBindMountPathToRealPath(const JobPtr& pJob,
                                    FilePath* pPath)
{
   // if the specified path is within one of the job's bind mounts
   // then fixup the path to point to the actual source mount directory
   for (const Mount& mount : pJob->mounts)
   {
      if (pPath->isWithin(FilePath(mount.mountPath)))
      {
         std::string subPathStr = pPath->getAbsolutePath().substr(mount.mountPath.size());

         // remove any preceding path slashes as FilePath class does not expect it
         boost::trim_left_if(subPathStr, boost::is_any_of("/"));

         if (mount.mountSource.mount.has_value())
         {
            MountPathVisitor visitor;
            FilePath mountSourcePath = boost::apply_visitor(visitor, mount.mountSource.mount.get());

            *pPath = mountSourcePath.completeChildPath(subPathStr);
            return;
         }
      }
   }
}

} // anonymous namespace

Api::Api(const std::string& pluginName,
         const std::string& hostname,
         const FilePath& scratchPath,
         bool saveUnspecifiedOutput,
         const boost::posix_time::time_duration& jobExpirationTime,
         const boost::posix_time::time_duration& jobPruneCheckTime,
         const boost::shared_ptr<IFrameworkCommunicator>& comms,
         core::system::AsioProcessSupervisor& supervisor,
         const boost::posix_time::time_duration& nodeConnectionTimeout) :
   ApiBase(comms),
   comms_(comms),
   fileUtils_(hostname, scratchPath, saveUnspecifiedOutput),
   nodeManager_(new NodeManager(comms->ioService(), fileUtils_, pluginName, hostname, nodeConnectionTimeout)),
   hostname_(hostname),
   jobExpirationTime_(jobExpirationTime),
   jobPruneCheckTime_(jobPruneCheckTime),
   supervisor_(supervisor)
{
}

Error Api::init()
{
   Error error = ApiBase::init();
   if (error)
      return error;

   boost::weak_ptr<Api> instance = boost::weak_ptr<Api>(boost::static_pointer_cast<Api>(shared_from_this()));
   jobPruner_.reset(
      new JobPruner(comms_->ioService(),
                    jobRepository_,
                    jobExpirationTime_,
                    jobPruneCheckTime_,
                    [instance](const JobPtr& pJob,
                               const DeleteHandler& onDelete,
                               const http::ErrorHandler& onError)
                    {
                       if (boost::shared_ptr<Api> strongPtr = instance.lock())
                       {
                          // erase job files
                          strongPtr->fileUtils_.deleteJobFiles(pJob->lock(), pJob);
                          onDelete();
                       }
                    }));

   // initialize file utils, which handle job persistence
   error = fileUtils_.init();
   if (error)
      return error;

   // initialize NodeManager to handle communication/synchronization
   // between nodes running in this cluster
   error = nodeManager_->init(jobRepository_, notifier_);
   if (error)
      return error;

   // perform bootstrapping to load jobs from file and initialize state
   error = bootstrap();
   if (error)
      return error;

   // start the job pruner which will prune jobs on an interval
   jobPruner_->restartPruneTimer();

   return Success();
}

JobRepositoryPtr Api::createJobRepository()
{
   // initialize job repository
   return JobRepositoryPtr(new JobRepository());
}

JobStatusNotifierPtr Api::createJobStatusNotifier()
{
   // create job status notifier
   return boost::make_shared<JobStatusNotifier>(
            boost::bind(&FileUtils::writeJobToFile, &fileUtils_, _1, _2));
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
      if (pJob->status == impls::Job::Status::Running ||
          pJob->status == impls::Job::Status::Pending)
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
               error = process_spawning::killProcess(pJob->pid.get(), SIGKILL, true);
               if (error)
               {
                  LOG_ERROR(error);
                  continue;
               }

               pJob->status = impls::Job::Status::Killed;
            }
         }
      }

      // re-persist job to reflect any changes to its status
      saveJob(pJob->lock(), pJob, true);
   }

   // prune any jobs that may have expired while the program was not running
   jobPruner_->pruneExpiredJobs();

   return Success();
}

void Api::setLastUpdateTime(const boost::unique_lock<boost::mutex> &jobLock, JobPtr pJob)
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
   boost::posix_time::milliseconds expiryTime((count > 5) ? 5000 : static_cast<int>(::pow(2, count)) * 100);

   boost::shared_ptr<boost::asio::deadline_timer> pTimer =
         boost::make_shared<boost::asio::deadline_timer>(comms_->ioService());
   pTimer->expires_from_now(expiryTime);
   pTimer->async_wait(boost::bind(&Api::onProcessWatchTimerCallback,
                                  boost::weak_ptr<Api>(boost::static_pointer_cast<Api>(shared_from_this())),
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

void Api::getClusterInfo(const boost::shared_ptr<ClusterInfoRequest>& request)
{
   json::Array configParams;
   configParams.push_back(JobConfig("pamProfile", "string").toJson());
   configParams.push_back(JobConfig("encryptedPassword", "string").toJson());
   configParams.push_back(JobConfig("initializationVector", "string").toJson());

   ClusterInfoResponse response(request->requestId,
                                nextResponseId(),
                                false,
                                json::Array(),
                                configParams,
                                json::Array());
   comms_->sendResponse(response);
}

void Api::submitJob(const boost::shared_ptr<SubmitJobRequest>& request,
                    JobPtr pJob)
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

   // validate user - if they do not exist, we cannot start a job for them
   std::string username = pJob->user;
   core::system::User jobUser;
   Error error = core::system::User::User::getUserFromIdentifier(username, jobUser);
   if (error)
   {
      LOG_ERROR(error);
      comms_->sendResponse(ErrorResponse(request->requestId,
                                         nextResponseId(),
                                         ResponseError::InvalidRequest,
                                         "Invalid user " + username));
      return;
   }

   // validate mounts
   for (const Mount& mount : mounts)
   {
      if (mount.mountSource.type != "host" ||
          !mount.mountSource.mount.has_value())
      {
         std::string json = mount.toJson().write();
         comms_->sendResponse(ErrorResponse(request->requestId,
                                            nextResponseId(),
                                            ResponseError::InvalidRequest,
                                            "Invalid mount: " + json + " - " +
                                               "only host mounts are supported"));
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
         comms_->sendResponse(ErrorResponse(request->requestId, nextResponseId(),
                                            ResponseError::InvalidRequest, "initializationVector required"));
         return;
      }

      if (iv.length() < 8)
      {
         comms_->sendResponse(ErrorResponse(request->requestId, nextResponseId(),
                                            ResponseError::InvalidRequest, "initializationVector too small "
                                            "- must be at least 8 bytes"));
         return;
      }

      // attempt to decrypt the password to forward on to rsandbox
      Error error = crypto::decryptBase64EncodedString(encryptedPassword, http::secure_cookie::getKey(),
                                                       iv, &decryptedPassword);
      if (error)
      {
         comms_->sendResponse(ErrorResponse(request->requestId, nextResponseId(),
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

      job_launcher::util::debugLog([=]() {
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
         {
            if (pJob->status == Job::Status::Pending)
            {
               // if the job is in pending status, we did not have a chance yet to consider it running
               // jobs should be allowed to enter the running state before finishing, so mark it as running
               // first before marking it as finished
               notifier_->updateJobStatus(lock, pJob, Job::Status::Running);
            }

            notifier_->updateJobStatus(lock, pJob, Job::Status::Finished);
         }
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
      job_launcher::util::debugLog([=]() {return output;});

      // we received stderr for the job - this generally indicates error output being
      // logged by rsandbox, since the job executable's stderr should be redirected by bash
      // to the job's specified output files
      //
      // write this stderr to the job's stderr file as the job user
      if (!stderrFile.isEmpty())
      {
         std::vector<std::string> args {output};
         ProcessResult result;
         Error error = process_spawning::runCommand("echo", args,
                                                    std::string(), std::vector<std::pair<std::string, std::string>>(),
                                                    username, stderrFile.getAbsolutePath(), stderrFile.getAbsolutePath(),
                                                    std::string(), std::string(), std::string(), std::vector<Mount>(),
                                                    &result);
         if (error)
         {
            error.addProperty("description",
                              "Could not write rsandbox error to job output file " +
                                 stderrFile.getAbsolutePath());
            LOG_ERROR(error);
         }

         if (result.exitStatus != 0)
         {
            LOG_ERROR_MESSAGE("Could not write rsandbox error to job output file " +
                                 stderrFile.getAbsolutePath() + " - " + result.stdErr);
         }
      }

   };

   // lock the job here to ensure that we are able to save its initial state
   // before updates are made (such as if the job exits) - also capture the update time
   // to ensure that the running job status is overwritten properly if it exits immediately
   boost::unique_lock<boost::mutex> lock = pJob->lock();
   boost::posix_time::ptime invocationTime = boost::posix_time::microsec_clock::universal_time();

   boost::shared_ptr<AsioAsyncChildProcess> child;
   error = process_spawning::runCommandAsync(supervisor_, isShellCommand, command, jobArgs,
                                             stdin, environment, username,
                                             stdoutFile.getAbsolutePath(), stderrFile.getAbsolutePath(),
                                             workingDirectory, pamProfile, decryptedPassword,
                                             mounts, callbacks, &child);
   if (error)
   {
      LOG_ERROR(error);

      comms_->sendResponse(ErrorResponse(request->requestId,
                                         nextResponseId(),
                                         ResponseError::UnknownError,
                                         "Could not launch process"));
      return;
   }

   // set initial running status
   pJob->pid = child->pid();

   // save job in memory
   saveJob(lock, pJob, false);

   // notify listeners that this new job has been started
   notifier_->updateJobStatus(lock, pJob, Job::Status::Pending, std::string(), invocationTime);

   // start timer to poll created process to determine when it has actually started
   // this is necessary because the desired process executes sometime in the future after
   // rsandbox is launched - rsandbox executes a lot of logic, including PAM initialization
   // which is very expensive, so we cannot say the process is running until the executable
   // has been changed from rsandbox to the desired target
   startProcessWatchTimer(pJob);

   json::Object outJobJson  = pJob->toJson();
   lock.unlock();

   // send job state to client
   comms_->sendResponse(JobStateResponse(request->requestId, nextResponseId(), outJobJson));
}

void Api::controlJob(const boost::shared_ptr<JobControlRequest>& request,
                     const JobPtr& pJob)
{
   uint64_t requestId = request->requestId;
   int operation = request->operation;

   // lock the state of the job while we attempt to change its state
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   if (pJob->host != hostname_)
   {
      // job is running on a different host, so proxy the request to them
      std::string uri = "/jobs/" + request->encodedJobId + "/control";
      std::string operationStr;

      JobOperation::toString(operation, &operationStr);
      json::Object postData;
      postData["operation"] = operationStr;

      nodeManager_->connectToNode(
               pJob->host,
               uri,
               request->requestUsername,
               postData,
               boost::bind(&Api::onProxiedJobControlResponseCallback,
                           boost::weak_ptr<Api>(boost::static_pointer_cast<Api>(shared_from_this())),
                           _1, requestId, pJob->id, uri),
               boost::bind(&Api::onProxiedJobControlErrorCallback,
                           boost::weak_ptr<Api>(boost::static_pointer_cast<Api>(shared_from_this())),
                           _1, requestId, pJob->id, uri),
               http::ChunkHandler());
      return;
   }

   // ensure the job has a pid
   if (!pJob->pid)
   {
      comms_->sendResponse(ErrorResponse(requestId,
                                         nextResponseId(),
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
            comms_->sendResponse(ErrorResponse(requestId,
                                               nextResponseId(),
                                               ResponseError::InvalidJobState,
                                               "Job must be running to suspend it"));
            return;
         }

         error = process_spawning::killProcess(pid, SIGSTOP, true);
         if (!error)
            notifier_->updateJobStatus(jobLock, pJob, Job::Status::Suspended);

         break;
      }
      case JobOperation::Stop:
      {
         if (pJob->status != Job::Status::Running)
         {
            comms_->sendResponse(ErrorResponse(requestId,
                                               nextResponseId(),
                                               ResponseError::InvalidJobState,
                                               "Job must be running to stop it"));
            return;
         }

         error = process_spawning::killProcess(pid, SIGTERM, true);

         // do not update the job status here - when it exits it will be updated
         break;
      }
      case JobOperation::Kill:
      {
         error = process_spawning::killProcess(pid, SIGKILL, true);
         if (!error)
            notifier_->updateJobStatus(jobLock, pJob, Job::Status::Killed);

         break;
      }
      case JobOperation::Resume:
      {
         error = process_spawning::killProcess(pid, SIGCONT, true);
         if (!error)
            notifier_->updateJobStatus(jobLock, pJob, Job::Status::Running);

         break;
      }
      default:
      {
         // unsupported operation
         BOOST_ASSERT(false);
         comms_->sendResponse(ErrorResponse(requestId,
                                            nextResponseId(),
                                            ResponseError::InvalidRequest,
                                            "Operation not supported"));
      }
   }

   if (error)
   {
      LOG_ERROR(error);
      comms_->sendResponse(ErrorResponse(requestId,
                                         nextResponseId(),
                                         ResponseError::JobControlFailure,
                                         "Failed to change job state"));
      return;
   }

   comms_->sendResponse(JobControlResponse(request->requestId,
                                           nextResponseId(),
                                           "Job command completed successfully",
                                           true));
}

void Api::onProxiedJobControlResponse(const http::Response& response,
                                      uint64_t requestId,
                                      const std::string& jobId,
                                      const std::string& uri)
{
   auto onError = [&](const Error& error)
   {
      if (error)
         LOG_ERROR(error);

      LOG_ERROR_MESSAGE("Received unexpected error response from " + uri + ": " + response.body());
      comms_->sendResponse(ErrorResponse(requestId,
                                         nextResponseId(),
                                         ResponseError::UnknownError,
                                         "Error proxying command to job node"));
   };

   json::Value val;
   Error error = val.parse(response.body());
   if (error || !val.isObject())
   {
      // received invalid error response
      onError(Error(error.getName(), error.getCode(), "Failed to parse proxied job response.", error, ERROR_LOCATION));
      return;
   }

   json::Object obj = val.getObject();

   if (response.statusCode() != http::status::Ok)
   {
      // invalid response received - send an ErrorResponse
      int errorCode = ResponseError::UnknownError;
      std::string errorMessage;
      error = json::readObject(obj,
                               "errorCode", errorCode,
                               "errorMessage", errorMessage);
      if (error)
      {
         onError(error);
         return;
      }

      comms_->sendResponse(ErrorResponse(requestId,
                                         nextResponseId(),
                                         errorCode,
                                         errorMessage));
   }
   else
   {
      // successful response - parse it and send it
      std::string statusMessage;
      bool operationComplete = false;
      error = json::readObject(obj,
                               "statusMessage", statusMessage,
                               "operationComplete", operationComplete);
      if (error)
      {
         onError(error);
         return;
      }

      comms_->sendResponse(JobControlResponse(requestId,
                                              nextResponseId(),
                                              statusMessage,
                                              operationComplete));
   }
}

void Api::onProxiedJobControlError(const Error& error,
                                   uint64_t requestId,
                                   const std::string& jobId,
                                   const std::string& uri)
{
   LOG_ERROR(error);
   LOG_ERROR_MESSAGE("Error sending job command to " + uri + " for job " + jobId);

   comms_->sendResponse(ErrorResponse(requestId,
                                      nextResponseId(),
                                      ResponseError::JobControlFailure,
                                      "Error proxying command to job node"));
}

boost::shared_ptr<OutputStream>
Api::createJobOutputStream(const boost::shared_ptr<JobOutputRequest>& request,
                           const JobPtr& pJob)
{
   boost::shared_ptr<OutputStream> stream;
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   auto onDataCallback = boost::bind(&ApiBase::onOutputDataCallback,
                                     boost::weak_ptr<ApiBase>(shared_from_this()),
                                     request->requestId, pJob->id, _1, _2);

   auto onErrorCallback = boost::bind(&ApiBase::onOutputErrorCallback,
                                      boost::weak_ptr<ApiBase>(shared_from_this()),
                                      request->requestId, pJob->id);
   if (pJob->host != hostname_)
   {
      // job is running on a different host, so proxy to the remote launcher node
      stream.reset(new ProxiedOutputStream(
                      nodeManager_,
                      pJob->host,
                      request->outputType,
                      request->encodedJobId,
                      request->requestUsername,
                      onDataCallback,
                      onErrorCallback));
   }
   else
   {
      // get the file paths of the job's output, specifying an empty path if it should be filtered out
      // based on outputType parameter
      boost::array<FilePath, 2> outputPaths = fileUtils_.getJobOutputPaths(pJob);
      FilePath stdout = (request->outputType == JobOutputType::Stdout ||
                         request->outputType == JobOutputType::Both) ?
               outputPaths.at(0) : FilePath();
      FilePath stderr = (request->outputType == JobOutputType::Stderr ||
                         request->outputType == JobOutputType::Both) ?
               outputPaths.at(1) : FilePath();

      // it is possible that the output was specified to be written within a bind mount
      // if this is the case, we need to actually stream the output from the mounting location,
      // not the path within the bind mount (since it only exists in the user's process)
      convertBindMountPathToRealPath(pJob, &stdout);
      convertBindMountPathToRealPath(pJob, &stderr);

      // only stream output updates if the job is not in a terminal state
      // if stream is false, the output stream will only flush the existing job output and then stop
      bool streamingMode = (pJob->status != Job::Status::Finished && pJob->status != Job::Status::Killed);

      // create a new stream
      stream.reset(new FileOutputStream(
                      supervisor_,
                      streamingMode,
                      pJob->user,
                      stdout,
                      stderr,
                      comms_->ioService(),
                      onDataCallback,
                      onErrorCallback));
   }

   return stream;
}

boost::shared_ptr<ResourceUtilizationStream>
Api::createJobResourceUtilizationStream(const boost::shared_ptr<JobResourceUtilizationRequest>& request,
                                        const JobPtr& pJob)
{
   boost::shared_ptr<ResourceUtilizationStream> stream;
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   // check to make sure the job is running and has a valid pid before attempting to create the stream
   if (pJob->status != Job::Status::Running || !pJob->pid)
   {
      jobLock.unlock();

      util::debugLog([&]() { return "Not creating stream for job " + pJob->id +
                             " - job is not running"; });

      sendJobNotRunningError(request->requestId);

      return stream;
   }

   util::debugLog([&]() { return "Creating stream for job " + pJob->id; });

   auto onDataCallback = boost::bind(&ApiBase::onResourceDataCallback,
                                     boost::weak_ptr<ApiBase>(shared_from_this()),
                                     request->requestId, pJob->id, _1, _2, _3);

   if (pJob->host != hostname_)
   {
      // this job is running on a different host so we need
      // to proxy the resource request to that launcher node
      stream.reset(new ProxiedResourceUtilizationStream(
                      nodeManager_,
                      request->requestId,
                      pJob->host,
                      request->encodedJobId,
                      request->requestUsername,
                      onDataCallback));
   }
   else
   {
      stream.reset(new LocalResourceUtilizationStream(
                      pJob->pid.get(),
                      request->requestId,
                      comms_->ioService(),
                      onDataCallback));
   }

   return stream;
}

void Api::getJobNetwork(const boost::shared_ptr<JobNetworkRequest>& request,
                        const JobPtr& pJob)
{
   // simply return the cached network info for every job
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();
   JobNetworkResponse response(request->requestId,
                               nextResponseId(),
                               pJob->host,
                               nodeManager_->nodeAddresses(pJob->host));
   comms_->sendResponse(response);
}

void Api::saveJob(const boost::unique_lock<boost::mutex>& jobLock,
                  JobPtr pJob, bool persist)
{
   // assert that job lock is held - the job lock MUST be acquired before calling this method
   // otherwise, the job could be edited in-memory while attempting to be stored
   BOOST_ASSERT(jobLock.owns_lock());

   // store job in memory
   jobRepository_->insertJob(pJob);

   if (persist)
   {
      // store job on disk
      fileUtils_.writeJobToFile(jobLock, pJob);
   }
}

size_t Api::numJobs() const
{
   return jobRepository_->numJobs();
}

Api::~Api()
{
   // signify to any nodes in the cluster that this node is going down
   // by removing its address file
   fileUtils_.removeIpAddressesFile();
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
