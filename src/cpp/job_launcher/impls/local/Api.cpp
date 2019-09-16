/*
 * Api.cpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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
#include <core/SafeConvert.hpp>
#include <core/StringUtils.hpp>
#include <core/Thread.hpp>

#include <core/system/Crypto.hpp>

#include <server_core/http/SecureCookie.hpp>

#include <impls/FileOutputStream.hpp>
#include <impls/ProcessSpawning.hpp>

#include <launcher/Util.hpp>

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

class MountValidationVisitor : public boost::static_visitor<Error>
{
public:
   Error operator()(const HostMount& mount) const
   {
      return Success();
   }

   Error operator()(const NfsMount& mount) const
   {
      Error paramError(core::json::errc::ParamInvalid, ERROR_LOCATION);
      paramError.addProperty("description",
                             "NfsMount type not supported");
      return paramError;
   }
};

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
         std::string subPathStr = pPath->absolutePath().substr(mount.mountPath.size());

         // remove any preceding path slashes as FilePath class does not expect it
         boost::trim_left_if(subPathStr, boost::is_any_of("/"));

         MountPathVisitor visitor;
         FilePath mountSourcePath = boost::apply_visitor(visitor, mount.mount);

         *pPath = mountSourcePath.childPath(subPathStr);
         return;
      }
   }
}

} // anonymous namespace

Api::Api(const std::string& hostname,
         const FilePath& scratchPath,
         bool saveUnspecifiedOutput,
         const boost::posix_time::time_duration& jobExpirationTime,
         const boost::posix_time::time_duration& jobPruneCheckTime,
         boost::shared_ptr<IFrameworkCommunicator> comms,
         core::system::AsioProcessSupervisor& supervisor) :
   ApiBase(comms),
   fileUtils_(hostname, scratchPath, saveUnspecifiedOutput),
   jobExpirationTime_(jobExpirationTime), jobPruneCheckTime_(jobPruneCheckTime),
   comms_(comms), supervisor_(supervisor), hostname_(hostname)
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

   // load IP addresses - these are cached and returned for each network request for a job
   // to quickly indicate where the job is running
   error = populateIpAddresses();
   if (error)
      return error;

   // start a network state listener to handle population of IP addresses when networks change
   // this prevents IP addresses from going stale to ensure jobs are always reachable
   // by keeping their most up-to-date IP information
   networkStateListener_.reset(new NetworkStateListener(
                                  boost::bind(&Api::onNetworkStateChangedCallback,
                                              boost::weak_ptr<Api>(boost::static_pointer_cast<Api>(shared_from_this())))));
   networkStateListener_->initialize();

   // perform bootstrapping to load jobs from file and initialize state
   error = bootstrap();
   if (error)
      return error;

   // start a file monitor to monitor for changes to job and commands files which are created
   // by other plugins starting/modifying jobs / writing job commands
   registerFileMonitor();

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

Error Api::populateIpAddresses()
{
   LOCK_MUTEX(networkMutex_)
   {
      // requires prior synchronization
      std::vector<IpAddress> addrs;
      Error error = core::system::ipAddresses(&addrs, true);
      if (error)
         return error;

      // copy addresses to ip address list
      std::vector<std::string> ipAddresses;
      for (const IpAddress& addr : addrs)
      {
         // remove loop-back and link local addresses
         if (addr.addr.find("127") != 0 &&
             addr.addr.find("::1") != 0 &&
             addr.addr.find("%") == std::string::npos)
         {
            ipAddresses.push_back(addr.addr);
         }
      }

      ipAddresses_[hostname_] = ipAddresses;

      // write IP address file to inform other nodes that our addresses have changed
      return fileUtils_.writeIpAddressesFile(ipAddresses_[hostname_]);
   }
   END_LOCK_MUTEX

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

   // clear any expired commands file
   std::vector<FilePath> files;
   error = fileUtils_.commandsPath().children(&files);
   if (error)
      return error;

   for (const FilePath& file : files)
   {
      error = file.removeIfExists();
      if (error)
         LOG_ERROR(error);
   }

   return Success();
}

void Api::registerFileMonitor()
{
   auto onError = [this](const Error& error)
   {
      LOG_ERROR(error);

      // unregister existing file monitors
      LOCK_MUTEX(monitorMutex_)
      {
         if (filesHandle_.has_value())
         {
            file_monitor::unregisterMonitor(filesHandle_.get());
            filesHandle_ = boost::none;
         }

         if (commandsHandle_.has_value())
         {
            file_monitor::unregisterMonitor(commandsHandle_.get());
            commandsHandle_ = boost::none;
         }
      }
      END_LOCK_MUTEX

      // attempt to reregister the monitor
      registerFileMonitor();
   };

   // register monitor to listen for job file changes
   file_monitor::Callbacks fileCallbacks;
   fileCallbacks.onRegistrationError = onError;
   fileCallbacks.onMonitoringError = onError;
   fileCallbacks.onFilesChanged = boost::bind(&Api::onJobFilesChangedCallback,
                                              boost::weak_ptr<Api>(boost::static_pointer_cast<Api>(shared_from_this())),
                                              _1);
   fileCallbacks.onRegistered = boost::bind(&Api::onJobFileMonitorRegisteredCallback,
                                            boost::weak_ptr<Api>(boost::static_pointer_cast<Api>(shared_from_this())),
                                            _1, _2);
   file_monitor::registerMonitor(fileUtils_.rootJobsPath(),
                                 true,
                                 file_monitor::excludeDirectoryFilter(hostname_),
                                 fileCallbacks);

   // register monitor to listen for incoming commands
   file_monitor::Callbacks commandCallbacks;
   commandCallbacks.onRegistrationError = onError;
   commandCallbacks.onMonitoringError = onError;
   commandCallbacks.onFilesChanged = boost::bind(&Api::onCommandFilesChangedCallback,
                                                 boost::weak_ptr<Api>(boost::static_pointer_cast<Api>(shared_from_this())),
                                                 _1);
   commandCallbacks.onRegistered = boost::bind(&Api::onCommandFileMonitorRegisteredCallback,
                                               boost::weak_ptr<Api>(boost::static_pointer_cast<Api>(shared_from_this())),
                                               _1, _2);
   file_monitor::registerMonitor(fileUtils_.commandsPath(),
                                 false,
                                 boost::function<bool(const FileInfo&)>(), /* no filter*/
                                 commandCallbacks);

   LOCK_MUTEX(monitorMutex_)
   {
      fileMonitorCheckTimer_.reset(new boost::asio::deadline_timer(comms_->ioService()));
   }
   END_LOCK_MUTEX

   pollFileMonitor();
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

void Api::getClusterInfo(uint64_t requestId,
                         const std::string& username)
{
   json::Array configParams;
   configParams.push_back(JobConfig("pamProfile", "string").toJson());
   configParams.push_back(JobConfig("encryptedPassword", "string").toJson());

   ClusterInfoResponse response(requestId, nextResponseId(), false, json::Array(),
                                configParams, json::Array());
   comms_->sendResponse(response);
}

void Api::submitJob(uint64_t requestId,
                    const std::string& username,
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
      job_launcher::util::debugLog([=]() {return output;});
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
   comms_->sendResponse(JobStateResponse(requestId, nextResponseId(), outJobJson));
}

void Api::controlJob(uint64_t requestId,
                     int operation,
                     const JobPtr& pJob)
{
   boost::optional<ErrorResponse> error = performControlJobOperation(requestId, operation, pJob);

   if (error)
   {
      comms_->sendResponse(error.get());
   }
   else
   {
      comms_->sendResponse(JobControlResponse(requestId, nextResponseId(),
                                              "Job command completed successfully", true));
   }
}

boost::optional<ErrorResponse> Api::performControlJobOperation(uint64_t requestId,
                                                               int operation,
                                                               const JobPtr& pJob)
{
   // lock the state of the job while we attempt to change its state
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   bool writeCommand = pJob->host != hostname_;
   auto writeCommandOperation = [=]() -> boost::optional<ErrorResponse>
   {
      Error error = fileUtils_.writeCommandFile(pJob->host, pJob->id, operation);
      if (error)
      {
         LOG_ERROR(error);
         return ErrorResponse(requestId,
                              nextResponseId(),
                              ResponseError::JobControlFailure,
                              "Internal error");
      }

      return boost::none;
   };

   // ensure the job has a pid
   if (!pJob->pid)
   {
      return ErrorResponse(requestId,
                           nextResponseId(),
                           ResponseError::JobControlFailure,
                           "Job pid unknown");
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
            return ErrorResponse(requestId,
                                 nextResponseId(),
                                 ResponseError::InvalidJobState,
                                 "Job must be running to suspend it");
         }

         if (writeCommand)
         {
            return writeCommandOperation();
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
            return ErrorResponse(requestId,
                                 nextResponseId(),
                                 ResponseError::InvalidJobState,
                                 "Job must be running to stop it");
         }

         if (writeCommand)
         {
            return writeCommandOperation();
         }

         error = process_spawning::killProcess(pid, SIGTERM, true);

         // do not update the job status here - when it exits it will be updated
         break;
      }
      case JobOperation::Kill:
      {
         if (writeCommand)
         {
            return writeCommandOperation();
         }

         error = process_spawning::killProcess(pid, SIGKILL, true);
         if (!error)
            notifier_->updateJobStatus(jobLock, pJob, Job::Status::Killed);

         break;
      }
      case JobOperation::Resume:
      {
         if (writeCommand)
         {
            return writeCommandOperation();
         }

         error = process_spawning::killProcess(pid, SIGCONT, true);
         if (!error)
            notifier_->updateJobStatus(jobLock, pJob, Job::Status::Running);

         break;
      }
      default:
      {
         // unsupported operation
         BOOST_ASSERT(false);
         return ErrorResponse(requestId,
                              nextResponseId(),
                              ResponseError::InvalidRequest,
                              "Operation not supported");
      }
   }

   if (error)
   {
      LOG_ERROR(error);
      return ErrorResponse(requestId,
                           nextResponseId(),
                           ResponseError::JobControlFailure,
                           "Failed to change job state");
   }

   return boost::none;
}

boost::shared_ptr<OutputStream>
Api::createJobOutputStream(uint64_t requestId,
                           int outputType,
                           const JobPtr& pJob)
{
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   // get the file paths of the job's output, specifying an empty path if it should be filtered out
   // based on outputType parameter
   boost::array<FilePath, 2> outputPaths = fileUtils_.getJobOutputPaths(pJob);
   FilePath stdout = (outputType == JobOutputType::Stdout || outputType == JobOutputType::Both) ?
            outputPaths.at(0) : FilePath();
   FilePath stderr = (outputType == JobOutputType::Stderr || outputType == JobOutputType::Both) ?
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
   boost::shared_ptr<OutputStream> stream(
            new FileOutputStream(
               supervisor_, streamingMode, pJob->user, stdout, stderr,
               boost::bind(&ApiBase::onOutputDataCallback,
                           boost::weak_ptr<ApiBase>(shared_from_this()),
                           requestId, pJob->id, _1, _2),
               boost::bind(&ApiBase::onOutputErrorCallback,
                           boost::weak_ptr<ApiBase>(shared_from_this()),
                           requestId, pJob->id)));

   return stream;
}

boost::shared_ptr<ResourceUtilizationStream>
Api::createJobResourceUtilizationStream(uint64_t requestId,
                                        const JobPtr& pJob)
{
   boost::shared_ptr<ResourceUtilizationStream> stream;

   // check to make sure the job is running and has a valid pid before attempting to create the stream
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();
   if (pJob->status != Job::Status::Running || !pJob->pid)
   {
      jobLock.unlock();

      util::debugLog([&]() { return "Not creating stream for job " + pJob->id +
                             " - job is not running"; });

      sendJobNotRunningError(requestId);

      return stream;
   }

   util::debugLog([&]() { return "Creating stream for job " + pJob->id; });

   stream.reset(new LocalResourceUtilizationStream(
                   pJob->pid.get(), requestId, comms_->ioService(),
                   boost::bind(&ApiBase::onResourceDataCallback,
                               boost::weak_ptr<ApiBase>(shared_from_this()),
                               requestId, pJob->id, _1, _2, _3)));
   return stream;
}

void Api::getJobNetwork(uint64_t requestId,
                        const JobPtr& pJob)
{
   // simply return the cached network info for every job
   LOCK_MUTEX(networkMutex_)
   {
      boost::unique_lock<boost::mutex> jobLock = pJob->lock();
      JobNetworkResponse response(requestId, nextResponseId(), pJob->host, ipAddresses_[pJob->host]);
      comms_->sendResponse(response);
   }
   END_LOCK_MUTEX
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

void Api::pollFileMonitorCallback(const boost::weak_ptr<Api>& weak,
                                  const boost::system::error_code& ec)
{
   if (boost::shared_ptr<Api> instance = weak.lock())
   {
      instance->pollFileMonitor(ec);
   }
}

void Api::pollFileMonitor(const boost::system::error_code& ec)
{
   if (ec == boost::asio::error::operation_aborted)
      return;

   file_monitor::checkForChanges();

   LOCK_MUTEX(monitorMutex_)
   {
      fileMonitorCheckTimer_->expires_from_now(boost::posix_time::milliseconds(200));
      fileMonitorCheckTimer_->async_wait(boost::bind(&Api::pollFileMonitorCallback,
                                                     boost::weak_ptr<Api>(boost::static_pointer_cast<Api>(shared_from_this())),
                                                     boost::asio::placeholders::error));
   }
   END_LOCK_MUTEX
}

void Api::onJobFileMonitorRegisteredCallback(const boost::weak_ptr<Api>& weak,
                                             file_monitor::Handle handle,
                                             const tree<FileInfo>& files)
{
   if (boost::shared_ptr<Api> instance = weak.lock())
   {
      instance->onJobFileMonitorRegistered(handle, files);
   }
}

void Api::onJobFileMonitorRegistered(file_monitor::Handle handle, const tree<FileInfo>& files)
{
   LOCK_MUTEX(monitorMutex_)
   {
      filesHandle_ = handle;
   }
   END_LOCK_MUTEX

   for (const FileInfo& fileInfo : files)
   {
      addOrUpdateJobFromFile(FilePath(fileInfo.absolutePath()));
   }
}

void Api::onJobFilesChangedCallback(const boost::weak_ptr<Api>& weak,
                                    const std::vector<FileChangeEvent>& events)
{
   if (boost::shared_ptr<Api> instance = weak.lock())
   {
      instance->onJobFilesChanged(events);
   }
}

void Api::onJobFilesChanged(const std::vector<FileChangeEvent>& events)
{
   for (const FileChangeEvent& event : events)
   {
      // skip removed files - this indicates the job was pruned but we handle pruning
      // of the job object internall ourselves
      if (event.type() == FileChangeEvent::FileRemoved)
         continue;

      addOrUpdateJobFromFile(FilePath(event.fileInfo().absolutePath()));
   }
}

void Api::addOrUpdateJobFromFile(const FilePath& file)
{
   if (!file.isRegularFile())
      return;

   if (file.filename() == "addrs")
   {
      LOCK_MUTEX(networkMutex_)
      {
         std::string host = file.parent().filename();

         std::vector<std::string> ipAddresses;
         Error error = fileUtils_.readIpAddressesFromFile(file, &ipAddresses);
         if (error)
         {
            LOG_ERROR(error);
            LOG_ERROR_MESSAGE("Could not update IP addresses for node " + host);
            return;
         }

         ipAddresses_[host] = ipAddresses;
      }
      END_LOCK_MUTEX

      return;
   }

   if (file.extension() != ".job")
      return;

   JobPtr pJob;
   Error error = fileUtils_.loadJobFromFile(file, &pJob);
   if (error)
   {
      LOG_ERROR(error);
      LOG_ERROR_MESSAGE("Could not load job file created by other node: " + file.absolutePath());
      return;
   }

   // check to see if we already have this job
   JobPtr pExistingJob = jobRepository_->getJobById(pJob->id, "*");
   if (pExistingJob)
   {
      // update job state
      boost::unique_lock<boost::mutex> jobLock = pExistingJob->lock();
      pExistingJob->pid = pJob->pid;
      pExistingJob->exitCode = pJob->exitCode;

      // set the last update time to now to ensure that
      // we will not be bitten by clock skew across nodes
      pExistingJob->lastUpdateTime = boost::posix_time::microsec_clock::universal_time();

      // notify listeners of the latest job state
      notifier_->updateJobStatus(jobLock, pExistingJob, pJob->status);
   }
   else
   {
      boost::unique_lock<boost::mutex> jobLock = pJob->lock();

      // save the job in memory - we do not persist it because we do not own it
      // the node that owns the job will handle persistence
      jobRepository_->insertJob(pJob);

      // clear the pJob status so that the notifier
      // can properly update the job status itself and notify as appropriate
      std::string latestStatus = pJob->status;
      pJob->status = "";

      // set the last update time to now to ensure that
      // we will not be bitten by clock skew across nodes
      pJob->lastUpdateTime = boost::posix_time::microsec_clock::universal_time();

      // notify listeners of the job state
      notifier_->updateJobStatus(jobLock, pJob, latestStatus);
   }
}

void Api::onCommandFileMonitorRegisteredCallback(const boost::weak_ptr<Api>& weak,
                                                 file_monitor::Handle handle,
                                                 const tree<FileInfo>& files)
{
   if (boost::shared_ptr<Api> instance = weak.lock())
   {
      instance->onCommandFileMonitorRegistered(handle, files);
   }
}

void Api::onCommandFileMonitorRegistered(file_monitor::Handle handle, const tree<FileInfo>& files)
{
   LOCK_MUTEX(monitorMutex_)
   {
      commandsHandle_ = handle;
   }
   END_LOCK_MUTEX

   for (const FileInfo& fileInfo : files)
   {
      processCommandFile(FilePath(fileInfo.absolutePath()));
   }
}

void Api::onCommandFilesChangedCallback(const boost::weak_ptr<Api>& weak,
                                        const std::vector<FileChangeEvent>& events)
{
   if (boost::shared_ptr<Api> instance = weak.lock())
   {
      instance->onCommandFilesChanged(events);
   }
}

void Api::onCommandFilesChanged(const std::vector<FileChangeEvent>& events)
{
   for (const FileChangeEvent& event : events)
   {
      // skip removed files - the only process that should remove commands in this folder
      // is our particular process, but not really anything to do if someone else removes them
      if (event.type() == FileChangeEvent::FileRemoved)
         continue;

      processCommandFile(FilePath(event.fileInfo().absolutePath()));
   }
}

void Api::processCommandFile(const FilePath& file)
{
   if (!file.isRegularFile() || file.extension() != ".cmd")
      return;

   std::string jobId;
   int operation;

   Error error = fileUtils_.readCommandFromFile(file, &jobId, &operation);
   if (error)
   {
      LOG_ERROR(error);
      LOG_ERROR_MESSAGE("Could not read command file created by other node");
      file.remove();
      return;
   }

   JobPtr pJob = jobRepository_->getJobById(jobId, "*");
   if (!pJob)
   {
      LOG_WARNING_MESSAGE("Received command for non-existent job: " + jobId);
      file.remove();
      return;
   }

   performControlJobOperation(0, operation, pJob);
   file.remove();
}

void Api::onNetworkStateChangedCallback(const boost::weak_ptr<Api>& weak)
{
   if (boost::shared_ptr<Api> instance = weak.lock())
   {
      instance->onNetworkStateChanged();
   }
}

void Api::onNetworkStateChanged()
{
   // update IP addresses
   Error error = populateIpAddresses();
   if (error)
   {
      LOG_ERROR(error);
      return;
   }
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
