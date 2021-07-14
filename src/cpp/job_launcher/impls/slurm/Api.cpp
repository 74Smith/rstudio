/*
 * Api.cpp
 *
 * Copyright (C) 2021 by RStudio, PBC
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

#include <cstdlib>

#include <boost/algorithm/string.hpp>

#include <shared_core/SafeConvert.hpp>

#include <impls/ProcessSpawning.hpp>

#include <launcher/Util.hpp>

#include "CommandUtils.hpp"
#include "Constants.hpp"
#include "Options.hpp"
#include "SlurmCommand.hpp"
#include "SlurmError.hpp"
#include "SlurmFileOutputStream.hpp"
#include "SlurmObjectHelpers.hpp"
#include "SlurmResourceUtilizationStream.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

Api::Api(AsioProcessSupervisor& supervisor,
         const boost::posix_time::time_duration& jobExpirationTime,
         const boost::posix_time::time_duration& jobPruneCheckTime,
         boost::shared_ptr<UserProfiles> pProfiles,
         const boost::shared_ptr<IFrameworkCommunicator> comms) :
    ApiBase(comms),
    supervisor_(supervisor),
    userProfiles_(pProfiles),
    comms_(comms),
    slurmTz_(new SlurmTimeZone(comms->ioService())),
    slurmApi_(new SlurmApi(slurmTz_, comms->ioService(), supervisor)),
    jobExpirationTime_(jobExpirationTime),
    jobPruneCheckTime_(jobPruneCheckTime)
{
}

Error Api::init() {
   Error error = ApiBase::init();
   if (error)
      return error;

   // Setup the pruner.
   SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());
   jobPruner_.reset(
      new JobPruner(comms_->ioService(),
                    jobRepository_,
                    jobExpirationTime_,
                    jobPruneCheckTime_,
                    [instance](const JobPtr& pJob,
                               const DeleteHandler& onDelete,
                               const http::ErrorHandler& onError)
                    {
                        boost::unique_lock<boost::mutex> lock = pJob->lock();
                        Error error = instance->slurmApi_->removeJob(pJob);
                        if (error)
                           onError(error);
                        else
                           onDelete();
                    }));

   // We need to get the timezone before we pull down jobs.
   error = slurmTz_->initialize();
   if (error)
      return error;

   // Bootstrap the plugin. We want to do this before initializing the job watcher, since the job
   // watcher requires access to the slurm cluster and bootstrap checks for that.
   error = bootstrap();
   if (error)
      return error;

   // Start the job watcher.
   slurmJobWatcher_.reset(
      new SlurmJobWatcher(slurmTz_,
                          slurmApi_,
                          jobRepository_,
                          notifier_,
                          jobPruner_));
   error = slurmJobWatcher_->initialize();
   if (error)
      return error;

   // start the job pruner
   jobPruner_->restartPruneTimer();

   return Success();
}

JobStatusNotifierPtr Api::createJobStatusNotifier()
{
   return boost::make_shared<JobStatusNotifier>();
}

JobRepositoryPtr Api::createJobRepository()
{
   return JobRepositoryPtr(new JobRepository());
}

void Api::getClusterInfo(const boost::shared_ptr<ClusterInfoRequest>& request)
{
   uint64_t requestId = request->requestId;
   std::string username = request->requestUsername;
   SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());

   Error error = slurmApi_->getPartitions(
      username,
      [instance, requestId, username](const std::vector<std::string>& partitions, Error error)
   {
      if (error)
         return instance->comms_->sendResponse(
            ErrorResponse(
               requestId,
               instance->nextResponseId(),
               ResponseError::UnknownError,
               "Failed to retrieve slurm partitions: " + error.getSummary()));

      // Make a json array of queues from the partitions.
      json::Array queues;
      for (std::string partition: partitions)
      {
         if (!partition.empty())
            queues.push_back(json::Value(partition));
      }

      // Populate the resource limits.
      core::system::User userObj;
      if (!instance->getUser(requestId, username, &userObj))
         return;

      json::Array constraints;
      if (options().enableGres())
      {
         PlacementConstraint gresConstraint(kGresConstraint);
         constraints.push_back(gresConstraint.toJson());
      }

      const std::set<SlurmConstraint>& customConstraints = options().constraints();
      for (const auto& con: customConstraints)
      {
         PlacementConstraint placeCons(con.Name);
         constraints.push_back(placeCons.toJson());
      }

      instance->comms_->sendResponse(ClusterInfoResponse(
         requestId,
         instance->nextResponseId(),
         false,
         queues,
         json::Array(),
         instance->getResourceLimits(userObj),
         constraints));
   });

   if (error)
      comms_->sendResponse(
         ErrorResponse(
            requestId,
            nextResponseId(),
            error.getCode(),
            error.getSummary()));
}

void Api::submitJob(const boost::shared_ptr<SubmitJobRequest>& request, JobPtr pJob)
{
   uint64_t requestId = request->requestId;

   core::system::User userObj;
   if (!getUser(requestId,  request->requestUsername, &userObj))
      return;

   if (!adjustResourceLimits(requestId, userObj, &pJob->resourceLimits))
      return;

   // set submission time of the job
   // this will eventually be overwritten when Slurm receives it
   // but we stamp this here so we have an initial value
   pJob->submissionTime = boost::posix_time::microsec_clock::universal_time();

   SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());
   Error error = slurmApi_->submitJob(
      pJob,
      ((request->username == "*") && (request->requestUsername == pJob->user)) ? pJob->user : request->username,
      [instance, pJob, requestId](Error error)
   {
      if (error)
      {
         if (error.getCode() == errc::InvalidRequest)
         {
            instance->comms_->sendResponse(
               ErrorResponse(
                  requestId,
                  instance->nextResponseId(),
                  ResponseError::InvalidRequest,
                  error.getSummary()));
         }
         else if (error.getCode() == errc::JobNotFound)
         {
            // We were unable to update the status of the job.
            instance->comms_->sendResponse(
               ErrorResponse(
                  requestId,
                  instance->nextResponseId(),
                  ResponseError::JobNotFound,
                  "Failed to retrieve job to update status."));
         }
         else
         {
            instance->comms_->sendResponse(
               ErrorResponse(
                  requestId,
                  instance->nextResponseId(),
                  ResponseError::UnknownError,
                  "Job submission failed: " + error.getSummary()));
         }
         return;
      }

      if (pJob->id.empty())
      {
         instance->comms_->sendResponse(
            ErrorResponse(
               requestId,
               instance->nextResponseId(),
               ResponseError::UnknownError,
               "Unable to parse job ID from job submission response."));
         return;
      }

      instance->jobRepository_->insertJob(pJob);
      instance->comms_->sendResponse(
         JobStateResponse(requestId, instance->nextResponseId(), pJob->toJson()));
   });

   if (error)
      comms_->sendResponse(
         ErrorResponse(
            requestId,
            nextResponseId(),
            error.getCode(),
            error.getSummary()));
}

void Api::controlJob(const boost::shared_ptr<JobControlRequest>& request, const JobPtr& pJob)
{
   uint64_t requestId = request->requestId;
   int operation = request->operation;
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());

   auto onResult = [instance, requestId](const Error& error)
   {
      if (error)
      {
         LOG_ERROR(error);
         instance->comms_->sendResponse(ErrorResponse(requestId, instance->nextResponseId(),
                                                      ResponseError::JobControlFailure,
                                                      "Failed to perform operation"));
      }
      else
         instance->comms_->sendResponse(JobControlResponse(requestId, instance->nextResponseId(),
                                                           "Job command completed successfully", true));
   };

   switch (operation)
   {
      case JobOperation::Cancel:
      {
         slurmApi_->cancelJob(pJob->id, pJob->user, onResult);
         return;
      }
      case JobOperation::Suspend:
      {
         // Suspending jobs must be done as an admin user.
         slurmApi_->suspendJob(pJob->id, onResult);
         return;
      }
      case JobOperation::Resume:
      {
         slurmApi_->resumeJob(pJob->id, onResult);
         return;
      }
      case JobOperation::Stop:
      {
         slurmApi_->stopJob(pJob->id, pJob->user, onResult);
         return;
      }
      case JobOperation::Kill:
      {
         slurmApi_->killJob(pJob->id, pJob->user, onResult);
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

boost::shared_ptr<OutputStream> Api::createJobOutputStream(const boost::shared_ptr<JobOutputRequest>& request,
                                                           const JobPtr& pJob)
{
   uint64_t requestId = request->requestId;
   int outputType = request->outputType;
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   // get the file paths of the job's output, specifying an empty path if it should be filtered out
   // based on outputType parameter
   FilePath stdout, stderr;

   if ((outputType == JobOutputType::Stderr) || (outputType == JobOutputType::Both))
      stderr = (pJob->stderrFile[0] == '/') ?
               FilePath(pJob->stderrFile) :
               FilePath(pJob->workingDirectory).completeChildPath(pJob->stderrFile);
   if ((outputType == JobOutputType::Stdout) || (outputType == JobOutputType::Both))
      stdout = (pJob->stdoutFile[0] == '/') ?
               FilePath(pJob->stdoutFile) :
               FilePath(pJob->workingDirectory).completeChildPath(pJob->stdoutFile);

   // only stream output updates if the job is not in a terminal state
   // if stream is false, the output stream will only flush the existing job output and then stop
   bool streamingMode = (pJob->status != Job::Status::Finished && pJob->status != Job::Status::Killed);

   // create a new stream
   return boost::shared_ptr<OutputStream>(
      new SlurmFileOutputStream(
         supervisor_,
         streamingMode,
         pJob->user,
         stdout,
         stderr,
         comms_->ioService(),
         boost::bind(&ApiBase::onOutputDataCallback,
                     boost::weak_ptr<ApiBase>(shared_from_this()),
                     requestId, pJob->id, _1, _2),
         boost::bind(&ApiBase::onOutputErrorCallback,
                     boost::weak_ptr<ApiBase>(shared_from_this()),
                        requestId, pJob->id),
         options().maxOutputFileSeconds()));
}

boost::shared_ptr<ResourceUtilizationStream> Api::createJobResourceUtilizationStream(
   const boost::shared_ptr<JobResourceUtilizationRequest>& request,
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

   stream.reset(new SlurmResourceUtilizationStream(
      pJob->id, requestId, pJob->user, slurmApi_,
      boost::bind(&ApiBase::onResourceDataCallback,
                  boost::weak_ptr<ApiBase>(shared_from_this()),
                  requestId, pJob->id, _1, _2, _3)));

   return stream;
}

void Api::getJobNetwork(const boost::shared_ptr<JobNetworkRequest>& request, const JobPtr& pJob)
{
   uint64_t requestId = request->requestId;

   if (pJob->host.empty())
      return comms_->sendResponse(
         JobNetworkResponse(requestId, nextResponseId(), "" , std::vector<std::string>()));

   SharedThis instance = boost::static_pointer_cast<Api>(shared_from_this());
   Error error = slurmApi_->getNodes(
      pJob,
      [instance, requestId, pJob](const std::vector<std::string> addresses, Error error)
   {
      if (error)
         return instance->comms_->sendResponse(
            ErrorResponse(
               requestId,
               instance->nextResponseId(),
               ResponseError::UnknownError,
               error.getSummary()));

      boost::unique_lock<boost::mutex> jobLock = pJob->lock();
      JobNetworkResponse response(requestId, instance->nextResponseId(), pJob->host, addresses);
      instance->comms_->sendResponse(response);
   });

   if (error)
      comms_->sendResponse(
         ErrorResponse(
            requestId,
            nextResponseId(),
            ResponseError::UnknownError,
            error.getSummary()));

}

Error Api::bootstrap()
{
   // Check the slurm version.
   slurmApi_->checkVersion();

   // Pull down the list of jobs for all users.
   JobList jobs;
   Error error = slurmApi_->getJobsSync("*", &jobs);
   if (error)
   {
      LOG_ERROR_MESSAGE("Unable to reach the Slurm cluster. Please check that slurmctld is running "
                        "and that the Slurm service user has permission to run Slurm commands.");
      LOG_ERROR(error);
      return error;
   }

   for (const auto& job: jobs)
   {
      JobPtr pJob;
      error = slurmJobToJob(job.second, slurmTz_, &pJob);
      if (error)
      {
         // Don't stop for an error on an individual job here - it could simply be a job that wasn't
         // submitted by this pluign.
         util::debugLog([error, job]() { return "Skipping job " + job.first + ". An error occurred while parsing: " + log::errorAsLogEntry(error); });
      }
      else
         jobRepository_->insertJob(pJob);
   }

   // prune any jobs that may have expired while the launcher wasn't running.
   jobPruner_->pruneExpiredJobs();

   return Success();
}

json::Array Api::getResourceLimits(const system::User& user)
{
   json::Array limits;
   if (!userProfiles_->disableCpuLimit(user))
   {
      std::string cpuLimitStr, cpuDefaultStr;
      double cpuLimit = userProfiles_->cpuLimit(user);
      double defaultCpu = userProfiles_->defaultCpu(user);

      if (cpuLimit != 0.0)
         cpuLimitStr = safe_convert::numberToString(cpuLimit);
      if (defaultCpu != 0.0)
         cpuDefaultStr = safe_convert::numberToString(defaultCpu);

      ResourceLimit cpuResourceLimit(ResourceLimit::Type::CpuCount, cpuLimitStr, cpuDefaultStr);
      limits.push_back(cpuResourceLimit.toJson());
   }

   if (!userProfiles_->disableMemLimit(user))
   {
      std::string memoryLimitStr, memoryDefaultStr;
      double memoryLimit = userProfiles_->memoryLimit(user);
      double defaultMemory = userProfiles_->defaultMemory(user);

      if (memoryLimit != 0.0)
         memoryLimitStr = safe_convert::numberToString(memoryLimit);
      if (defaultMemory != 0.0)
         memoryDefaultStr = safe_convert::numberToString(defaultMemory);

      ResourceLimit memoryResourceLimit(ResourceLimit::Type::Memory, memoryLimitStr, memoryDefaultStr);
      limits.push_back(memoryResourceLimit.toJson());
   }

   if (options().enableGpus())
   {
      const std::set<std::string>& gpuTypes = options().gpuTypes();
      
      if (gpuTypes.empty())
      {
         std::string gpuLimitStr, gpuDefaultStr;
         double gpuLimit = userProfiles_->gpuLimit(user);
         double gpuDefault = userProfiles_->defaultGpu(user);

         if (gpuLimit > 0.0)
            gpuLimitStr = safe_convert::numberToString(gpuLimit);
         if (gpuDefault >= 0.0)
            gpuDefaultStr = safe_convert::numberToString(gpuDefault);

         ResourceLimit gpuResourceLimit(gpuResourceName(), gpuLimitStr, gpuDefaultStr);
         limits.push_back(gpuResourceLimit.toJson());
      }

      for (const auto& type: gpuTypes)
      {
         std::string gpuLimitStr, gpuDefaultStr;
         double gpuLimit = userProfiles_->gpuLimit(user, type);
         double gpuDefault = userProfiles_->defaultGpu(user, type);

         if (gpuLimit > 0.0)
            gpuLimitStr = safe_convert::numberToString(gpuLimit);
         if (gpuDefault >= 0.0)
            gpuDefaultStr = safe_convert::numberToString(gpuDefault);

         ResourceLimit gpuResourceLimit(gpuResourceName(type), gpuLimitStr, gpuDefaultStr);
         limits.push_back(gpuResourceLimit.toJson());
      }
   }

   return limits;
}

bool Api::adjustResourceLimits(uint64_t requestId, const system::User& user, std::vector<ResourceLimit>* pLimits)
{
   std::set<std::string> gpuTypes = options().gpuTypes();

   double cpuLimit = userProfiles_->cpuLimit(user);
   double memoryLimit = userProfiles_->memoryLimit(user);
   double genGpuLimit = 0.0;
   if (options().enableGpus())
      genGpuLimit = userProfiles_->gpuLimit(user);

   bool cpuLimitSpecified = false,
        memoryLimitSpecified = false,
        genGpuLimitSpecified = false;

   // check to ensure requested cpu and memory limits are within permissable range
   for (const ResourceLimit& limit : (*pLimits))
   {
      if (limit.type == ResourceLimit::Type::CpuCount)
      {
         if (!validateLimit(requestId, cpuLimit, limit.value, "CPU"))
            return false;

         cpuLimitSpecified = true;
      }
      else if (limit.type == ResourceLimit::Type::Memory)
      {
         if (!validateLimit(requestId, memoryLimit, limit.value, "Memory"))
            return false;

         memoryLimitSpecified = true;
      }
      else if (limit.type == gpuResourceName())
      {
         if (!validateLimit(requestId, genGpuLimit, limit.value, limit.type, true /** allow zero **/))
            return false;

        genGpuLimitSpecified = true;
      }
      else
      {
            
         for (const auto& type: gpuTypes)
         {
            if (limit.type == gpuResourceName(type))
            {
               double gpuLimit = userProfiles_->gpuLimit(user, type);
               if (!validateLimit(requestId, gpuLimit, limit.value, limit.type, true /** allow zero **/))
                  return false;
               
               gpuTypes.erase(type);
               break;
            }
         }
      }
   }

   // stamp default limits if none were specified
   if (!cpuLimitSpecified)
   {
      double defaultCpu = userProfiles_->defaultCpu(user);
      if (defaultCpu != 0.0)
         pLimits->emplace_back(ResourceLimit::Type::CpuCount, safe_convert::numberToString(defaultCpu));
   }

   if (!memoryLimitSpecified)
   {
      double defaultMemory = userProfiles_->defaultMemory(user);
      if (defaultMemory != 0.0)
         pLimits->emplace_back(ResourceLimit::Type::Memory, safe_convert::numberToString(defaultMemory));
   }

   if (options().enableGpus() && options().gpuTypes().empty() && !genGpuLimitSpecified)
   {
      double defaultGpus = userProfiles_->defaultGpu(user);
      if (defaultGpus != 0.0)
         pLimits->emplace_back(gpuResourceName(), safe_convert::numberToString(defaultGpus));
   }
   else if (options().enableGpus() && !gpuTypes.empty())
   {
      for (const auto& type: gpuTypes)
      {
         double defaultGpus = userProfiles_->defaultGpu(user, type);
         if (defaultGpus != 0.0)
         {
            pLimits->emplace_back(
               gpuResourceName(type),
               safe_convert::numberToString(defaultGpus));
         }
      }
   }

   return true;
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
