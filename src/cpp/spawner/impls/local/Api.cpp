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

#include <core/Algorithm.hpp>
#include <core/FileSerializer.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>
#include <core/SafeConvert.hpp>
#include <core/StringUtils.hpp>
#include <core/system/Crypto.hpp>

#include <impls/ProcessSupervisor.hpp>
#include <spawner/Util.hpp>

#include "Api.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

using namespace core;
using namespace core::system;
using namespace plugins;

Api::Api(const core::FilePath& scratchPath, boost::shared_ptr<IFrameworkCommunicator> comms) :
   scratchPath_(scratchPath), comms_(comms), responseId_(0)
{
}

void Api::init()
{
   // register request handlers
   comms_->registerRequestHandler((ClusterInfoRequestHandler)boost::bind(&Api::getClusterInfo, this, _1));
   comms_->registerRequestHandler((SubmitJobRequestHandler)boost::bind(&Api::submitJob, this, _1));
   comms_->registerRequestHandler((JobStateRequestHandler)boost::bind(&Api::getJobState, this, _1));
   comms_->registerRequestHandler((JobStatusRequestHandler)boost::bind(&Api::getJobStatus, this, _1));
   comms_->registerRequestHandler((JobControlRequestHandler)boost::bind(&Api::controlJob, this, _1));
   comms_->registerRequestHandler((JobOutputRequestHandler)boost::bind(&Api::getJobOutput, this, _1));
   comms_->registerRequestHandler((JobResourceUtilizationRequestHandler)
                                  boost::bind(&Api::getJobResourceUtilization, this, _1));
}

std::string Api::generateId()
{
   // generate random bytes
   std::vector<unsigned char> random;
   crypto::random(16, &random);

   // turn them into a base-64 encoded string
   std::string id;
   crypto::base64Encode(random, &id);

   return id;
}

void Api::getClusterInfo(boost::shared_ptr<ClusterInfoRequest> request)
{
   json::Array configParams;
   configParams.push_back(JobConfig("pamProfile", "string").toJson());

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

   std::vector<std::string> jobArgs = pJob->args;
   std::string command = pJob->exe;

   if (command.empty())
   {
      // run the command through the shell
      command = "/bin/sh";

      // rebuild the args since bash expects one quoted argument to be supplied
      std::string argsStr = algorithm::join(jobArgs, " ");
      std::string bashCommand = pJob->command + " " + argsStr;
      jobArgs = {"-c", bashCommand};
   }

   std::string pamProfile;
   for (const JobConfig& param : pJob->config)
   {
      if (param.name == "pamProfile")
      {
         pamProfile = param.value;
         break;
      }
   }

   std::string mountOpts;
   for(const Mount& mount : pJob->mounts)
   {
      mountOpts += "--mount " + mount.source + ":" + mount.target;
      if (mount.readOnly)
         mountOpts += ":ro ";
   }
   string_utils::trimWhitespace(mountOpts);

   // create an empty launch profile for invoking the sandbox
   // the launch profile is needed to specify the standard input
   // to specify to the sandbox process, but we do not support sending input directly
   r_util::SessionLaunchProfile profile;
   json::Object profileJson = r_util::sessionLaunchProfileToJson(profile);
   std::string stdin = json::write(profileJson);

   // build process args
   std::vector<std::string> args
   {
      "--username",
      username
   };

   if (!pJob->workingDirectory.empty())
   {
      args.push_back("--workingdir");
      args.push_back(pJob->workingDirectory);
   }

   if (!pamProfile.empty())
   {
      args.push_back("--pam-profile");
      args.push_back(pamProfile);
   }

   if (!mountOpts.empty())
      args.push_back(mountOpts);

   args.push_back(command);

   // append all program arguments
   for(const std::string& arg : jobArgs)
   {
      args.push_back(arg);
   }

   // build process callbacks
   boost::shared_ptr<AsioAsyncChildProcess> child;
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
      pJob->status = "Finished";

      writeJobToFile(pJob);
   };

   // build process options
   ProcessOptions options;
   options.runAsUser = "root"; // rsandbox must be run with root privilege

   // lock the job here to ensure that we are able to save its initial state
   // before updates are made (such as if the job exits)
   boost::unique_lock<boost::mutex> lock = pJob->lock();

   boost::shared_ptr<AsioProcessSupervisor> supervisor = process_supervisor::get();
   error = supervisor->runProgram(kSandboxPath, args, options, callbacks, &child);
   if (error)
   {
      LOG_ERROR(error);

      comms_->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                         ResponseError::UnknownError, "Could not launch process"));
      return;
   }

   // write launch profile into rsandbox's standard input
   child->writeToStdin(stdin, true);

   // set running status
   pJob->pid = child->pid();
   pJob->status = "Running";
   pJob->id = generateId();

   // save initial job state
   saveJob(pJob);
   lock.unlock();

   // send job state to client
   json::Object outJobJson = pJob->toJson();
   comms_->sendResponse(JobStateResponse(requestId, nextResponseId(), outJobJson));
}

void Api::getJobState(boost::shared_ptr<JobStateRequest> request)
{

}

void Api::getJobStatus(boost::shared_ptr<JobStatusRequest> request)
{

}

void Api::controlJob(boost::shared_ptr<JobControlRequest> request)
{

}

void Api::getJobOutput(boost::shared_ptr<JobOutputRequest> request)
{

}

void Api::getJobResourceUtilization(boost::shared_ptr<JobResourceUtilizationRequest> request)
{

}

void Api::saveJob(JobPtr pJob)
{
   // store job in memory
   boost::unique_lock<boost::mutex> lock(mutex_);
   jobs_.insert({pJob->id, pJob});
   lock.unlock();

   // store job on disk
   writeJobToFile(pJob);
}

void Api::writeJobToFile(JobPtr pJob)
{
   std::string jsonContents = json::write(pJob->toJson());
   std::string filename = "proc." + safe_convert::numberToString(pJob->pid);
   core::writeStringToFile(scratchPath_.childPath(filename), jsonContents,
                           string_utils::LineEndingPosix);
}

} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio
