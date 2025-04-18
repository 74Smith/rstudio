/*
 * LaunchJobApi.cpp
 *
 * Copyright (C) 2024 by Posit, PBC
 *
 * Unless you have received this program directly from Posit pursuant
 * to the terms of a commercial license agreement with Posit, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

 #include "WorkbenchApi.hpp"

#include <server/gatekeeper/FeatureGating.hpp>
#include <server/auth/api/AuthToken.hpp>
#include <server/auth/api/AuthTokenStore.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <session/SessionWorkspaces.hpp>
#include <core/r_util/RSessionContext.hpp>

#include "../ServerJobLauncher.hpp"
#include "../ServerJobLauncherRpc.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace api {

void handleLaunchAuditedJobRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection)
{
   json::JsonRpcRequest request;

   Error error;
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::Audited_Jobs, &error)) {
      LOG_DEBUG_MESSAGE("Audited jobs is not allowed at current license level.");
      writeErrorResponse(ptrConnection, error);
      return;
   }

   if (getServerBoolOption(kFeatureAuditedJobs) == false)
   {
      LOG_DEBUG_MESSAGE("Audited jobs is not enabled.");
      error = core::Error(boost::system::errc::permission_denied,
                  "Audited jobs is not enabled.", ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }

   error = json::parseJsonRpcRequest(ptrConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }
   if (ptrConnection->request().method() != "POST" || request.method != kMethodLaunchAuditedJob)
   {
      error = core::Error(boost::system::errc::invalid_argument,
                  "Invalid request method: " + ptrConnection->request().method() +
                  " " + request.method, ERROR_LOCATION);
      writeErrorResponse(ptrConnection, error);
      return;
   }

   json::Object params = request.kwparams;
   std::string requestUser;
   json::Object job;
   bool applyConfigSettings = true;

   error = json::readObject(params, "audited_job", job);
   // Let's api users by-pass launcher mounts and other things that are added to the job
   if (!error)
      error = json::getOptionalParam(params, "apply_config_settings", true, &applyConfigSettings);

   // This is normally in the job so look for it there for auth
   if (!error)
      error = json::getOptionalParam(job, "user", std::string(), &requestUser);

   if (error)
   {
      writeErrorResponse(ptrConnection, error);
      return;
   }

   if (getServerBoolOption(kAuditedJobsVanillaRequired))
   {
      std::string exe;
      error = json::getOptionalParam(job, "exe", std::string(""), &exe);
      if (error)
      {
         writeErrorResponse(ptrConnection, error);
         return;
      }

      json::Array args;
      error = json::getOptionalParam(job, "args", json::Array(), &args);
      if (error)
      {
         writeErrorResponse(ptrConnection, error);
         return;
      }
      
      // This is largely best effort - we only handle cases where R is passed in explicitly as the exe like,
      // * R
      // * /usr/bin/R
      if (exe == "R" ||  boost::algorithm::ends_with(exe, "/R"))
      {
         // check if --vanilla is already in the args
         bool hasVanilla = false;
         for (const json::Value& arg : args)
         {
            if (arg.isString())
            {
               std::string argString = arg.getString();
               if (argString == "--vanilla")
               {
                  hasVanilla = true;
                  break;
               }
            }
         }

         // If it's already there, we don't need to do anything - otherwise add it.
         if (hasVanilla)
         {
            LOG_DEBUG_MESSAGE("R audited job already has --vanilla.");
         } 
         else 
         {
            json::Array newArgs;
            newArgs.push_back("--vanilla");
            for (const json::Value& arg : args)
            {
               newArgs.push_back(arg);
            }
            job["args"] = newArgs;
            
            LOG_DEBUG_MESSAGE("Added --vanilla to R audited job.");
         }
      }
   }

   std::string authUser;
   // Because this api starts a new job for a user, it requires impersonate - i.e. super-admin privs 
   // whereas stopping a session only requires admin
   if (!api::validateRequest(ptrConnection, requestUser, Permission::WRITE, AccessLevel::USER,
                           true /* impersonate */, false /* allow cookie */, true /* require user */, &authUser) || authUser.empty())
   {
      ptrConnection->response().setStatusCode(http::status::Unauthorized);
      ptrConnection->writeResponse();
      return;
   }

   core::Result<core::json::Object> result = convertJobToPwbSupervisor(job, authUser, true /* isAudited */);
   if (!result)
   {
      writeErrorResponse(ptrConnection, result.error());
      return;
   }
   json::Object finalJob = result.value();

   // Is there a use case where we should just look at the auth-token
   if (authUser.empty())
   {
      LOG_DEBUG_MESSAGE("Missing 'user' field in job or auth token");
      ptrConnection->response().setStatusCode(http::status::Unauthorized);
      ptrConnection->writeResponse();
   }

   // Fill in auth user in the job 
   if (!finalJob.hasMember("user"))
      finalJob["user"] = authUser;

   auto idResult = auth::handler::getUserId(authUser);
   if (!idResult)
   {
      Error error = idResult.error();
      if (error.getCode() == boost::system::errc::invalid_argument)
      {
         ptrConnection->response().setStatusCode(http::status::BadRequest);
         error = Error(boost::system::errc::invalid_argument,
                       "Cannot launch audited job for user that does not exist: " + authUser,
                       ERROR_LOCATION);
      }
      else
      {
         LOG_DEBUG_MESSAGE("Cannot launch audited job for user " + authUser + ", failed to get user id");
         ptrConnection->response().setStatusCode(http::status::InternalServerError);
      }
      writeErrorResponse(ptrConnection, error);
      return;
   }

   job_launcher::rpc::submitJobFromApi(authUser, ptrConnection, finalJob, applyConfigSettings, true /* audit */);
}

} // namespace api
} // namespace server
} // namespace rstudio
