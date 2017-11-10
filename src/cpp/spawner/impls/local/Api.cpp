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

#include <atomic>

#include <core/Algorithm.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>
#include <core/StringUtils.hpp>
#include <core/system/Crypto.hpp>

#include <impls/FrameworkCommunicator.hpp>
#include <impls/Job.hpp>
#include <impls/ProcessSupervisor.hpp>

#include "Api.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {
namespace api {

using namespace core;
using namespace core::system;
using namespace plugins;

namespace {

std::atomic<uint64_t> s_responseId(0);

uint64_t nextResponseId()
{
   return s_responseId.fetch_add(1) + 1;
}

std::string generateId()
{
   // generate random bytes
   std::vector<unsigned char> random;
   crypto::random(16, &random);

   // turn them into a base-64 encoded string
   std::string id;
   crypto::base64Encode(random, &id);

   return id;
}

} // anyonymous namespace

void getClusterInfo(boost::shared_ptr<ClusterInfoRequest> request)
{
   const boost::shared_ptr<FrameworkCommunicator>& comms = frameworkCommunicator();

   json::Array configParams;
   configParams.push_back(JobConfig("pamProfile", "string").toJson());

   ClusterInfoResponse response(request->requestId, nextResponseId(), false, json::Array(),
                                configParams, json::Array());
   comms->sendResponse(response);
}

void submitJob(boost::shared_ptr<SubmitJobRequest> request)
{
   const boost::shared_ptr<FrameworkCommunicator>& comms = frameworkCommunicator();

   uint64_t requestId = request->requestId;
   const json::Object& jobJson = request->job;

   // parse the job
   impls::Job job;
   Error error = Job::fromJson(jobJson, &job);

   if (error)
   {
      std::string errorMessage = "Invalid job object: " + error.getProperty("description");
      comms->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                        ResponseError::InvalidRequest, errorMessage));
      return;
   }

   std::string username = request->username;

   // if auth is turned off or the request was sent by a super user, request username will be "*"
   // in that case, we need to turn to the json payload to determine what user to launch the process as
   if (username == "*")
      username = job.user;

   if (username.empty())
   {
      comms->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                        ResponseError::InvalidRequest, "Username must not be empty"));
      return;
   }

   std::vector<std::string> jobArgs = job.args;
   std::string command = job.exe;

   if (command.empty())
   {
      // run the command through bash
      command = "/bin/bash";

      // rebuild the args since bash expects one quoted argument to be supplied
      std::string argsStr = algorithm::join(job.args, " ");
      std::string bashCommand = job.command + " " + argsStr;
      std::string quotedBashCommand = "\"" + bashCommand + "\"";
      jobArgs = {"-c", quotedBashCommand};
   }

   std::string pamProfile;
   for (const JobConfig& param : job.config)
   {
      if (param.name == "pamProfile")
      {
         pamProfile = param.value;
         break;
      }
   }

   std::string mountOpts;
   for(const Mount& mount : job.mounts)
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

   if (!job.workingDirectory.empty())
   {
      args.push_back("--workingdir");
      args.push_back(job.workingDirectory);
   }

   if (!pamProfile.empty())
   {
      args.push_back("--pam-profile");
      args.push_back(pamProfile);
   }

   if (!mountOpts.empty())
      args.push_back(mountOpts);

   args.push_back(command);

   // append all program argument
   for(const std::string& arg : jobArgs)
   {
      args.push_back(arg);
   }

   // build process callbacks
   ProcessCallbacks callbacks;
   callbacks.onExit = [&](int exitCode)
   {
      LOG_INFO_MESSAGE("Process exited");
   };

   callbacks.onStdout = [](ProcessOperations&, const std::string& output)
   {
      LOG_INFO_MESSAGE(output);
   };

   callbacks.onStderr = [](ProcessOperations&, const std::string& output)
   {
      LOG_ERROR_MESSAGE(output);
   };

   // build process options
   ProcessOptions options;
   options.runAsUser = "root"; // rsandbox must be run with root privilege

   boost::shared_ptr<AsioProcessSupervisor> supervisor = process_supervisor::get();

   boost::shared_ptr<AsioAsyncChildProcess> child;
   error = supervisor->runProgram(kSandboxPath, args, options, callbacks, &child);
   if (error)
   {
      LOG_ERROR(error);

      comms->sendResponse(ErrorResponse(requestId, nextResponseId(),
                                        ResponseError::UnknownError, "Could not launch process"));
      return;
   }

   // write launch profile into rsandbox's standard input
   child->writeToStdin(stdin, true);

   // return running status
   job.status = "Running";
   job.id = generateId();
   json::Object outJobJson = job.toJson();

   comms->sendResponse(JobStateResponse(requestId, nextResponseId(), outJobJson));
}

void getJobState(boost::shared_ptr<JobStateRequest> request)
{

}

void getJobStatus(boost::shared_ptr<JobStatusRequest> request)
{

}

void controlJob(boost::shared_ptr<JobControlRequest> request)
{

}

void getJobOutput(boost::shared_ptr<JobOutputRequest> request)
{

}

void getJobResourceUtilization(boost::shared_ptr<JobResourceUtilizationRequest> request)
{

}

} // namespace api
} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio
