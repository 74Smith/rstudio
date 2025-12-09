/*
 * WorkbenchApi.cpp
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
#include "VersionEndpoint.hpp"
#include "GetHistoricalSessionApi.hpp"
#include "GetSessionApi.hpp"

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <sstream>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/ServerScheduler.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/session/ServerSessionProxy.hpp>
#include <server/gatekeeper/FeatureGating.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>
#include <server/ServerObject.hpp>

#include "../job_launcher/Job.hpp"
#include "../workspaces/Workspaces.hpp"
#include <session/SessionWorkspaces.hpp>


using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace api {

Error initialize()
{
   if (!server::options().serverOffline())
   {
      uri_handlers::add(kApiPrefix + kMethodVersion, boost::bind(handleVersionRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodGetComputeEnvs, boost::bind(handleGetComputeEnvsRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodGetHistoricalSession, boost::bind(handleGetHistoricalSessionRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodGetSession, boost::bind(handleGetSessionRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodLaunchSession, boost::bind(handleLaunchSessionRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodLaunchJob, boost::bind(handleLaunchJobRequest, _1));;
      uri_handlers::add(kApiPrefix + kMethodLaunchAuditedJob, boost::bind(handleLaunchAuditedJobRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodStopSession, boost::bind(handleStopSessionRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodStopJob, boost::bind(handleStopJobRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodStopAuditedJob, boost::bind(handleStopAuditedJobRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodGetJobOutput, boost::bind(handleGetJobOutputRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodGetAuditedJobOutput, boost::bind(handleGetAuditedJobOutputRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodGetAuditedJobDetails, boost::bind(handleGetAuditedJobDetailsRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodGetUsers, boost::bind(handleGetUsersRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodResumeSession, boost::bind(handleResumeSessionRequest, _1));
      uri_handlers::add(kApiPrefix + kMethodCloseProject, boost::bind(handleCloseProjectRequest, _1));
   }

   initializeUserModel(server()->ioContext());

   return Success();
}

void sendRequestToWorkspaces(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                             const std::string& methodName,
                             const std::string& username,
                             const json::Object& forwardParams,
                             core::http::ResponseHandler responseHandler,
                             core::http::ErrorHandler errorHandler)
{
   core::r_util::SessionContext context(username, session::workspaces::workspacesSessionScope());

   ptrConnection->setUsername(username);

   LOG_DEBUG_MESSAGE("Start proxy to rworkspaces method: " + methodName + ": " + ptrConnection->request().debugInfo());

   server::workspaces::sendMethodToWorkspaces(
                  ptrConnection->ioContext(),
                  username,
                  methodName,
                  forwardParams,
                  responseHandler,
                  errorHandler,
                  core::http::ChunkHandler(),
                  server::session_proxy::sessionRetryProfile(ptrConnection, context));
}

// Like the above but for requests like /workspaces/new_session_url that are not expecting JsonRpc
void sendJsonPostRequestToWorkspaces(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                                     const std::string& uri,
                                     const std::string& username,
                                     const json::Object& forwardParams,
                                     core::http::ResponseHandler responseHandler,
                                     core::http::ErrorHandler errorHandler)
{
   core::r_util::SessionContext context(username, session::workspaces::workspacesSessionScope());
   std::string streamFile = r_util::sessionContextFile(context);
   FilePath streamPath = server_core::sessions::local_streams::streamPath(streamFile);

   // send http request asynchronously to the session
   boost::shared_ptr<core::http::LocalStreamAsyncClient> pClient(
    new core::http::LocalStreamAsyncClient(ptrConnection->ioContext(), streamPath));
   core::http::Request& sessionRequest = pClient->request();
   sessionRequest.setMethod("POST");
   sessionRequest.setUri(uri);
   sessionRequest.setHeader("Accept", "application/json");

   pClient->setConnectionRetryProfile(server::session_proxy::sessionRetryProfile(ptrConnection, context));

   // there's no handler for individual chunks so close the connection once we're done
   sessionRequest.setHeader("Connection", "close");

   sessionRequest.setContentType("application/json");
   sessionRequest.setBody(forwardParams.write());

   pClient->execute(responseHandler, errorHandler);
}

// e.g. GET /workspaces/shutdown_sessions?sessionIds=a9083314
void sendGetRequestToWorkspaces(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                                const std::string& uri,
                                const std::string& username,
                                core::http::ResponseHandler responseHandler,
                                core::http::ErrorHandler errorHandler)
{
   core::r_util::SessionContext context(username, session::workspaces::workspacesSessionScope());
   std::string streamFile = r_util::sessionContextFile(context);
   FilePath streamPath = server_core::sessions::local_streams::streamPath(streamFile);

   // send http request asynchronously to the session
   boost::shared_ptr<core::http::LocalStreamAsyncClient> pClient(
    new core::http::LocalStreamAsyncClient(ptrConnection->ioContext(), streamPath));
   core::http::Request& sessionRequest = pClient->request();
   sessionRequest.setMethod("GET");
   sessionRequest.setUri(uri);

   pClient->setConnectionRetryProfile(server::session_proxy::sessionRetryProfile(ptrConnection, context));

   // there's no handler for individual chunks so close the connection once we're done
   sessionRequest.setHeader("Connection", "close");

   pClient->execute(responseHandler, errorHandler);
}

/*
 * For API requests, validates the connection provided, returns the AuthUser, that's always
 * the username, when provided no success, or could be the token name if no user is provided.
 * When both are provided, the rules to determine whether this user is an admin or can impersonate
 * the other user apply.
 */
bool validateRequest(boost::shared_ptr<core::http::AsyncConnection> ptrConnection,
                     const std::string& username, Permission permission, AccessLevel accessLevel,
                     bool impersonate, bool allowAuthCookie, bool requireUser, std::string* pAuthUser)
{
   // Check license tier for Workbench API access
   Error error;
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::WorkbenchApi, &error))
   {
      LOG_WARNING_MESSAGE("Workbench API access denied: " + error.getProperty("description"));
      return false;
   }

   const core::http::Request& request = ptrConnection->request();
   std::string tokenUser;
   std::string requestUser;

   // when these get used in the UI check cookie first for performance
   if (!tokenStore().validateApiRequest(request, username, permission, accessLevel, impersonate, requireUser, &tokenUser, &requestUser))
   {
      if (allowAuthCookie)
      {
         std::string cookieUser = auth::handler::getUserIdentifier(request, &(ptrConnection->response()),
                                 true /* enforce userListCookie for licensing like main filter */);
         if (!cookieUser.empty())
         {
            if (username.empty() || username == cookieUser)
            {
               ptrConnection->setUsername(cookieUser);
               LOG_DEBUG_MESSAGE("Valid auth cookie for api request: " + request.debugInfo());
               *pAuthUser = cookieUser;
               return true;
            }
            LOG_ERROR_MESSAGE("Ignoring cookie user: " + cookieUser + " that not match request user: " + username +
                              " in: " + ptrConnection->request().debugInfo());
         }
      }
   }
   else
   {
      *pAuthUser = requestUser; // may be empty if not a user token
      ptrConnection->setUsername(requestUser); // improves debugInfo
      return true;
   }
   return false;
}

core::Error getJsonString(const core::json::Object& params, const std::string& key,
                          bool optional, std::string* pRes)
{
   auto it = params.find(key);
   if (it != params.end())
   {
      json::Value paramVal = (*it).getValue();
      if (paramVal.isString())
         *pRes = paramVal.getString();
      else
         return core::Error(boost::system::errc::invalid_argument, "Expected string for: " + key, ERROR_LOCATION);
   }
   else if (!optional)
      return core::Error(boost::system::errc::invalid_argument, "Missing required string value for: " + key, ERROR_LOCATION);

   return Success();
}

void writeErrorResponse(boost::shared_ptr<core::http::AsyncConnection> ptrConnection, const Error& error)
{
   Error respError = error;
   respError.addProperty("request-id", ptrConnection->request().debugInfo());
   LOG_ERROR(respError);
   json::setJsonRpcError(respError, &(ptrConnection->response()));
   ptrConnection->writeResponse();
}


core::Result<core::json::Object> convertJobToPwbSupervisor(const core::json::Object& job, const std::string& username, bool isAudited){
   // This function swaps the exe + args value of the job to use pwb-supervisor. This also sets the stdin value
   // to the profile which pwb-supervisor will use to launch the job.
   std::string exe;
   json::Array args;

   Error error = json::readObject(job, "exe", exe);
   if (!error)
      error = json::getOptionalParam(job, "args", json::Array(), &args);
   if (error)
      return Unexpected(error);

   std::string pwbSupervisorPath = getServerStringOption(kPwbSupervisorPath);
   r_util::ProjectId projectId(kProjectScript);
   r_util::SessionScope scope = r_util::SessionScope::fromProjectId(projectId, "00000");

   r_util::SessionLaunchProfile profile;
   profile.context = r_util::SessionContext(username, scope);
   profile.executablePath = exe;
   for (const json::Value& val : args)
   {
      std::string arg = val.getString();
      profile.config.args.push_back(std::make_pair(arg, ""));
   }

   std::string profileStr = r_util::sessionLaunchProfileToJson(profile).write();

   core::json::Array supervisorArgs = json::toJsonArray(std::vector<std::string>{
      "--forward-environment=1",
      "--working-dir=~"
   });

   if (isAudited)
   {
      if (getServerBoolOption(kAuditedJobsDetailsEnvironment)) {
         supervisorArgs.push_back("--audit-details-environment");
      }
      if (getServerBoolOption(kAuditedJobsDetailsUserDefined)){
         supervisorArgs.push_back("--audit-details-user-defined");
      }
   }

   core::json::Object newJob;
   newJob["stdin"] = profileStr;
   newJob["exe"] = pwbSupervisorPath;
   newJob["args"] = supervisorArgs;

   json::Value result = json::Object::mergeObjects(job, newJob);
   return result.getObject();
}


} // namespace api
} // namespace server
} // namespace rstudio
