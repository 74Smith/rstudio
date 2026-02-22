/*
 * ServerJobLauncherRpc.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include "core/Log.hpp"
#include "core/Result.hpp"
#include "core/http/Response.hpp"
#include "shared_core/Error.hpp"
#include <boost/system/detail/errc.hpp>
#include <boost/system/detail/error_code.hpp>
#include <core/FileUtils.hpp>
#define RSTUDIO_DEBUG_MACROS_DISABLED

#include "ServerJobLauncherRpc.hpp"

#include <boost/algorithm/string.hpp>
#include <boost/filesystem.hpp>
#include <unordered_map>

#include <core/Base64.hpp>
#include <core/DistributedEvents.hpp>
#include <core/ExponentialBackoff.hpp>
#include <core/SocketRpc.hpp>
#include <core/ZipUtil.hpp>
#include <core/http/AsyncClient.hpp>
#include <core/http/HeaderCookieConstantsOverlay.hpp>
#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/User.hpp>

#include <core/gatekeeper/GateFeatures.hpp>
#include <server_core/http/ConnectionContext.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <server_core/launcher/LauncherConstants.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>
#include <server_core/ServerDatabase.hpp>

#include <monitor/MonitorConstants.hpp>

#include "./audited_jobs/AuditDetailsStore.hpp"
#include "./audited_jobs/JobJsonBuilder.hpp"
#include "./audited_jobs/ServerAuditedJobs.hpp"
#include "./job_launcher/ConfigConstants.hpp"
#include "./job_launcher/Job.hpp"
#include "./runtimes/Runtime.hpp"
#include "./runtimes/RuntimeJson.hpp"
#include "./runtimes/RuntimeStore.hpp"
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPasswordManager.hpp>
#include <server/ServerPaths.hpp>
#include <server/auth/ServerAuthCommon.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/session/ServerSessionManager.hpp>
#include <server/session/ServerSessionProxyOverlay.hpp>
#include <server/session/ServerSessionRpc.hpp>
#include <server/session/SessionRefreshTokenManager.hpp>
#include <server/DBSessionStoragePolicy.hpp>

#include <server/gatekeeper/FeatureGating.hpp>
#include <server/jupyter/Jupyter.hpp>
#include <server/positron/Positron.hpp>
#include <server/vscode/VSCode.hpp>

#include <session/SessionConstants.hpp>

#include "ServerJobLauncher.hpp"
#include "ServerJobLauncherParams.hpp"
#include "ServerMetrics.hpp"
#include "ServerPAMAuthOverlay.hpp"
#include "ServerRVersions.hpp"
#include "load_balancer/LoadBalancer.hpp"
#include "ppm/PPMClient.hpp"
#include "runtimes/Runtime.hpp"
#include "runtimes/RuntimeJson.hpp"
#include "runtimes/RuntimesRpc.hpp"

using namespace rstudio::server::runtimes;

#define kRpcLauncherSessionBaseUri "job_launcher_session_rpc"

using namespace rstudio::core;
using namespace rstudio::core::distributed_events;
using namespace boost::placeholders;
using namespace rstudio::server::audited_jobs;
using namespace rstudio::server::ppm;
using namespace rstudio::server::runtimes;

enum StreamType
{
   DistEvtStream,
   HttpStream
};

enum ResponseFormat
{
   HTTP,
   RPC
};

namespace rstudio {
namespace server {
namespace job_launcher {
namespace rpc {

namespace {

boost::mutex s_mutex;     // for dist streams and s_job*Listeners
boost::mutex s_httpMutex; // for http streams and s_job*HttpConns

unsigned int s_maxStreamsPerUser = 3; // set via kMaxStreamsPerUser option

// session hook env variables
static constexpr const char* kSessionHooksPathEnvVar = "SESSION_HOOKS_PATH";
static constexpr const char* kSessionHooksStartEnvVar = "SESSION_HOOKS_START";
static constexpr const char* kSessionHooksStopEnvVar = "SESSION_HOOKS_STOP";
static constexpr const char* kSessionIdEnvVar = "SESSION_ID";
static constexpr const char* kProjectNameEnvVar = "PROJECT_NAME";
static constexpr const char* kProjectIdEnvVar = "PROJECT_ID";
static constexpr const char* kSessionEditorEnvVar = "SESSION_EDITOR";
static constexpr const char* kUserEnvVar = "USER";
static constexpr const char* kHomeEnvVar = "HOME";
static constexpr const char* kPositronEnforcedSettingsEnvVar =
    "POSITRON_ENFORCED_SETTINGS";

// regex
static constexpr const char* kEnvironmentVariableRegex =
    "[a-zA-Z_][a-zA-Z0-9_]*";

static constexpr const char* kShellSeperatorCharacter = ":";
static constexpr const char* kShellSeperatorCharacterRegex = "[:]";

// Tracks DistEvtStream requests
typedef std::map<std::string, rstudio::job_launcher::client::StreamHandlePtr>
    StreamMap;
typedef boost::function<void(const rstudio::job_launcher::impls::JobPtr job)>
    ValidateJobSuccessCallback;
typedef boost::function<void(const core::Error& error)>
    ValidateJobFailureCallback;

StreamMap s_jobStatusListeners;
StreamMap s_jobOutputListeners;
StreamMap s_jobResourceUtilizationListeners;

// Tracks HttpStream requests
typedef boost::shared_ptr<
    std::vector<boost::shared_ptr<server_core::http::ConnectionContext>>>
    HttpConnList;
typedef std::map<std::string, HttpConnList> HttpConnMap;

HttpConnMap s_jobStatusHttpConns;
HttpConnMap s_jobOutputHttpConns;
HttpConnMap s_jobResourceUtilizationHttpConns;

std::unordered_map<std::string, std::string> s_clusterCache;
boost::mutex s_clusterCacheMutex;

Error extractHooks(const std::string hookPhase,
                   const json::Array hooks,
                   const std::vector<std::string> globalHooks,
                   const std::string baseScriptPath,
                   std::string* stringHooks)
{

   boost::regex shellName(kShellSeperatorCharacterRegex);

   for (std::string globalHook : globalHooks)
   {
      boost::algorithm::trim(globalHook);
      if (boost::regex_match(globalHook, shellName))
      {
         return core::Error(boost::system::errc::invalid_argument,
                            "Session hooks must not match '" +
                                std::string(kShellSeperatorCharacterRegex) +
                                "'. '" + globalHook + "' is not valid.",
                            ERROR_LOCATION);
      }

      if (stringHooks->empty())
      {
         *stringHooks = globalHook;
      }
      else
      {
         *stringHooks = *stringHooks + kShellSeperatorCharacter + globalHook;
      }
   }

   for (const json::Value& elementJson : hooks)
   {
      if (!json::isType<json::Object>(elementJson))
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      std::string exe;

      Error error = json::readObject(elementJson.getObject(), "exe", exe);

      boost::algorithm::trim(exe);

      boost::filesystem::path exePath = baseScriptPath + "/" + exe;
      if (!exePath.is_absolute())
      {
         return core::Error(boost::system::errc::invalid_argument,
                            "Executables must not use relative paths. '" +
                                exePath.string() + "' is invalid.",
                            ERROR_LOCATION);
      }

      if (!boost::filesystem::exists(exePath))
      {
         return core::Error(boost::system::errc::invalid_argument,
                            "Executable does not exist. '" + exePath.string() +
                                "' is invalid.",
                            ERROR_LOCATION);
      }

      if (boost::regex_match(exe, shellName))
      {
         return core::Error(boost::system::errc::invalid_argument,
                            "Session hooks must not match  '" +
                                std::string(kShellSeperatorCharacterRegex) +
                                "'. '" + exe + "' is not valid.",
                            ERROR_LOCATION);
      }

      if (error)
         return error;

      if (stringHooks->empty())
      {
         *stringHooks = exe;
      }
      else
      {
         *stringHooks = *stringHooks + kShellSeperatorCharacter + exe;
      }
   }
   return Success();
}

Error extractEnvironment(const r_util::SessionContext sessionContext,
                         const json::Array startHooks,
                         const json::Array stopHooks,
                         const json::Array extraEnvironment,
                         const std::string name,
                         core::system::Options& environment)
{
   static const std::set<std::string> blockedlist = {kSessionHooksPathEnvVar,
                                                     kSessionHooksStartEnvVar,
                                                     kSessionHooksStopEnvVar,
                                                     kSessionIdEnvVar,
                                                     kProjectNameEnvVar,
                                                     kPositronEnforcedSettingsEnvVar,
                                                     kSessionEditorEnvVar,
                                                     kUserEnvVar,
                                                     kHomeEnvVar};

   for (const json::Value& elementJson : extraEnvironment)
   {
      LOG_DEBUG_MESSAGE("Adding environment variables.");
      if (!json::isType<json::Object>(elementJson))
         return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

      std::string name;
      std::string value;

      boost::regex environmentVariableName(kEnvironmentVariableRegex);

      Error error = json::readObject(
          elementJson.getObject(), "name", name, "value", value);
      if (error)
         return error;

      if (!boost::regex_match(name, environmentVariableName))
      {
         return core::Error(boost::system::errc::invalid_argument,
                            "Environment variable names must match '" +
                                std::string(kEnvironmentVariableRegex) +
                                "'. '" + name + "' is not valid.",
                            ERROR_LOCATION);
      }

      if (blockedlist.find(name) != blockedlist.end())
      {
         return core::Error(boost::system::errc::invalid_argument,
                            "Environment variable names must not match a "
                            "reserved environment variable name.",
                            ERROR_LOCATION);
      }

      environment.push_back(std::make_pair(name, value));
   }

   if (getServerBoolOption(kSessionHooksEnabled))
   {
      std::string sessionHooksPath = getServerStringOption(kSessionHooksPath);
      environment.push_back({kSessionHooksPathEnvVar, sessionHooksPath});

      environment.push_back(
          {kSessionIdEnvVar, sessionContext.scope.sessionId()});
      environment.push_back({kProjectNameEnvVar, name});
      environment.push_back(
          {kProjectIdEnvVar, sessionContext.scope.projectId().asString()});
      environment.push_back(
          {kSessionEditorEnvVar,
           boost::to_lower_copy(sessionContext.scope.workbench())});

      std::string sessionStartHooks;
      std::vector<std::string> globalStartHooks;
      boost::split(globalStartHooks,
                   getServerStringOption(kSessionHooksStart),
                   boost::is_any_of(","));
      Error error = extractHooks("start",
                                 startHooks,
                                 globalStartHooks,
                                 sessionHooksPath,
                                 &sessionStartHooks);
      if (error)
         return error;

      if (!sessionStartHooks.empty())
      {
         LOG_DEBUG_MESSAGE("Adding session start hooks: " + sessionStartHooks);
         environment.push_back(
             std::make_pair(kSessionHooksStartEnvVar, sessionStartHooks));
      }

      std::string sessionStopHooks;
      std::vector<std::string> globalStopHooks;
      boost::split(globalStopHooks,
                   getServerStringOption(kSessionHooksStop),
                   boost::is_any_of(","));
      error = extractHooks("stop",
                           stopHooks,
                           globalStopHooks,
                           sessionHooksPath,
                           &sessionStopHooks);

      if (error)
         return error;

      if (!sessionStopHooks.empty())
      {
         LOG_DEBUG_MESSAGE("Adding session stop hooks: " + sessionStopHooks);
         environment.push_back(
             std::make_pair(kSessionHooksStopEnvVar, sessionStopHooks));
      }
   }

   return Success();
}

Error getTypeForClusterName(std::string name, std::string& outType)
{
   s_clusterCacheMutex.lock();

   Error err = Success();
   try
   {
      outType = s_clusterCache.at(name);
   }
   catch (const std::exception& e)
   {
      err = Error("NotFound", 1, ERROR_LOCATION);
      err.addProperty("description", e.what());
   }

   s_clusterCacheMutex.unlock();

   return err;
}

bool getRequestParams(const http::Request& request,
                      std::string* pRpcMethod,
                      std::string* pSessionId,
                      std::string* pUsername)
{
   const std::string& uri = request.uri();

   std::vector<std::string> uriParts;
   boost::split(uriParts, uri, boost::is_any_of("/"));

   if (uriParts.size() < 4)
      return false;

   *pRpcMethod = uriParts.back();
   uriParts.pop_back();
   *pSessionId = uriParts.back();
   uriParts.pop_back();
   *pUsername = uriParts.back();
   uriParts.pop_back();

   // the next uri segment should be our hardcoded route
   // if it's not, this is an invalid uri
   if (uriParts.back() != kRpcLauncherSessionBaseUri)
      return false;

   return true;
}

/**
 * @brief Set container parameters for a job
 * @param pJob Job to set container params for
 * @param username Username of the user submitting the job
 * @return Success if the params could be set, Error otherwise
 *
 * This function sets the container parameters for a job. Specifically, it sets
 * the user and group IDs for the job to run as, and the supplemental group IDs
 * for the job to run with (if available). It will override any existing values
 * to ensure that the job is run as the correct user.
 */
Error setJobContainerParams(const rstudio::job_launcher::impls::JobPtr& pJob,
                            const std::string& username)
{
   if (!pJob->container.has_value())
   {
      LOG_ERROR_MESSAGE("Job does not have a container");
      return Success();
   }
   // Get user info
   core::system::User userInfo;
   const auto userIdError =
       core::system::getUserFromUsername(username, userInfo);
   if (userIdError)
   {
      return userIdError;
   }
   const auto userId = static_cast<int>(userInfo.getUserId());
   const auto groupId = static_cast<int>(userInfo.getGroupId());
   if (pJob->container.get().runAsUserId.has_value())
   {
      const auto existingRunAsUserId = pJob->container.get().runAsUserId.get();
      if (existingRunAsUserId != userId)
      {
         LOG_WARNING_MESSAGE(
             "Server Job Launcher submit job: runAsUserId " +
             std::to_string(existingRunAsUserId) + " does not match user id " +
             std::to_string(userId) + " for user " + username +
             ". Overriding runAsUserId to " + std::to_string(userId) + ".");
      }
   }
   pJob->container.get().runAsUserId = userId;
   pJob->container.get().runAsGroupId = groupId;
   pJob->container.get().supplementalGroupIds.clear();
   if (getServerBoolOption(kLauncherSessionsContainerForwardGroups))
   {
      const auto userGroupIds = core::system::group::userGroupIds(userInfo);
      for (const auto& groupId : userGroupIds)
      {
         pJob->container.get().supplementalGroupIds.push_back(
             static_cast<int>(groupId));
      }
   }
   return Success();
}

/**
 * @brief Validate job parameters
 * @param pJob Job to validate
 * @param username Username of the user submitting the job
 * @param onSuccess Success callback
 * @param onFailure Failure callback
 *
 * This function is called by the job launcher client to validate job
 * parameters before submitting the job. It is called before the job is
 * submitted to the job launcher.
 *
 * If the job is containerized, this function will also set container
 * parameters for the job (e.g. user and group IDs).
 */
void validateJobParams(const rstudio::job_launcher::impls::JobPtr pJob,
                       const std::string& username,
                       const ValidateJobSuccessCallback onSuccess,
                       const ValidateJobFailureCallback onFailure)
{
   if (pJob->cluster.empty())
   {
      onFailure(Error(json::errc::ParamMissing, "Job requires the \"cluster\" parameter", ERROR_LOCATION));
      return;
   }

   // Get cluster info
   launcherClient()->getCluster(
       pJob->cluster,
       username,
       [=](const json::Object& cluster)
       {
          bool supportsContainers;
          const auto error = json::getOptionalParam(
              cluster, "supportsContainers", false, &supportsContainers);
          if (error)
          {
             onFailure(error);
             return;
          }
          if (supportsContainers)
          {
             // If the job is containerized, override container params
             // runAsUserId, runAsGroupId, and supplementalGroupIds
             if (pJob->container.has_value())
             {
                const auto setParamError =
                    setJobContainerParams(pJob, username);
                if (setParamError)
                {
                   onFailure(setParamError);
                   return;
                }
             }
             else
             {
                // return failure with an error message stating that if the
                // cluster supports containers, the job must be containerized
                LOG_ERROR_MESSAGE(
                    "Job Submission failed: Cluster " + pJob->cluster +
                    " supports containers, but job is not containerized.");
                onFailure(Error(json::errc::ParamMissing,
                                pJob->cluster +
                                    " requires the \"container\" parameter",
                                ERROR_LOCATION));
             }
          }

          onSuccess(pJob);
       },
       [=](const core::Error& error) { onFailure(error); });
}

bool validateLauncherRpcAuth(
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    const std::string& username,
    const std::string& requestUsername)
{
   bool hasRpcSecret =
       pConnection->request().containsHeader(kServerRpcSecretHeader);
   // ensure that the request username is the same as the actual username
   // otherwise, ensure that the real user is trusted to be able to send RPC
   // messages to the target session (via presence of rpc secret key)
   if (username != requestUsername && !hasRpcSecret)
   {
      LOG_WARNING_MESSAGE("Job Launcher RPC " +
                          pConnection->request().uri() +
                             " received on behalf of a different user, "
                             "but lacked permission. Actual user: " +
                             username + ", request user: " + requestUsername);

      pConnection->response().setError(http::status::Unauthorized,
                                       "User mismatch");
      pConnection->writeResponse();
      return false;
   }

   LOG_DEBUG_MESSAGE("Start job launcher rpc request: " +
                     pConnection->request().debugInfo());

   // If RPC secret is present, this is an internal RPC that was already validated
   // Skip auth cookie refresh for internal RPCs
   if (hasRpcSecret)
   {
      LOG_DEBUG_MESSAGE("Job Launcher RPC authenticated via secret - skipping auth cookie refresh for user: " + username);
      return true;
   }
 
   if (!auth::handler::refreshAuthCookies(
           username, pConnection->request(), &pConnection->response()))
   {
      LOG_DEBUG_MESSAGE("Returning 401 for job launcher rpc request: " +
                        pConnection->request().uri());
      pConnection->response().setError(
          http::status::Unauthorized,
          "Unauthorized - Maximum active session time exceeded");
      pConnection->writeResponse();
      return false;
   }

   return true;
}

bool handleLicenseError(boost::shared_ptr<http::AsyncConnection> ptrConnection,
                        const Error& error)
{
   if (error.getCode() == boost::system::errc::operation_not_permitted)
   {
      std::string licenseError = error.getProperty("licenseError");
      if (!licenseError.empty())
      {
         json::setJsonRpcError(
             licenseError == "users"
                 ? Error(json::errc::MaxUsersReached, ERROR_LOCATION)
                 : Error(json::errc::MaxSessionsReached, ERROR_LOCATION),
             &(ptrConnection->response()));
         return true;
      }

      std::string profileError = error.getProperty("profileError");
      if (profileError == "sessions")
      {
         json::setJsonRpcError(
             Error(json::errc::LimitSessionsReached, ERROR_LOCATION),
             &(ptrConnection->response()));
         return true;
      }
   }

   return false;
}

void onLauncherRpcError(
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    const Error& error)
{
   json::setJsonRpcError(error, &pConnection->response());

   if (error.getCode() ==
       rstudio::job_launcher::client::errc::InvalidStatusCode)
   {
      std::string statusCodeStr = error.getProperty("statusCode");
      int statusCode = safe_convert::stringTo<int>(statusCodeStr, http::status::InternalServerError);
      LOG_ERROR_MESSAGE("Job launcher api response error: " + error.asString() + " for: " + pConnection->request().debugInfoFinal());
      // proxy launcher's status code. The JSON rpc error body will have the error details.
      pConnection->response().setStatusCode(statusCode);
   }
   else if (error.getCode() ==
            rstudio::job_launcher::client::errc::ObjectNotFound)
   {
      LOG_DEBUG_MESSAGE("Job launcher rpc not found response: " + error.asString() + " for: " + pConnection->request().debugInfoFinal());
      // not found error (maps to 404), e.g. getJobResourceUtilization when job is not running
      pConnection->response().setStatusCode(http::status::NotFound);
   }
   else if (error.getCode() == json::errc::ParamMissing || json::isJsonReadError(error))
   {
      LOG_ERROR_MESSAGE("Job launcher - param missing error: " + error.asString() + " for: " + pConnection->request().debugInfoResponse(pConnection->response()));
      pConnection->response().setStatusCode(http::status::BadRequest);
      pConnection->response().setStatusMessage(error.getMessage());
   }
   else if (!handleLicenseError(pConnection, error))
   {
      // generic error indicating that the job launcher is not properly accessible
      // (parse errors / communication errors)
      pConnection->response().setStatusCode(http::status::ServiceUnavailable);
      pConnection->response().setStatusMessage(error.getMessage());
      LOG_ERROR_MESSAGE("Job launcher rpc error: " + error.asString() + " for: " + pConnection->request().debugInfoResponse(pConnection->response()));
   }

   pConnection->writeResponse();
}

void onAuditedJobsRpcError(
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    const Error& error)
{
   LOG_ERROR_MESSAGE(
       "Audited jobs RPC error: " + error.asString() +
       " for request: " + pConnection->request().debugInfoFinal());

   json::setJsonRpcError(error, &pConnection->response(), true);

   std::string statusCodeStr = error.getProperty("statusCode");
   pConnection->response().setStatusCode(safe_convert::stringTo<int>(
       statusCodeStr, http::status::InternalServerError));

   pConnection->writeResponse();
}

void forwardRpcToSession(
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    const std::string& sessionId,
    const std::string& rpcMethod,
    const std::string& requestUsername,
    const http::ResponseHandler& onResponse,
    const http::ErrorHandler& onError,
    const StaleEndpointHandler& onStaleEndpoint)
{
   Error error = job_launcher::launcherClient()->getSessionJob(
       sessionId,
       requestUsername,
       false,
       false,
       [=](const rstudio::job_launcher::impls::JobPtr& pJob)
       {
          http::Request request;
          request.assign(pConnection->request());
          request.setUri("/rpc/" + rpcMethod);

          Error error = job_launcher::sendJobSessionRequest(
              request, pJob, onResponse, onError, onStaleEndpoint);
          if (error)
             onError(error);
       },
       onError);

   if (error)
      onError(error);
}

/*
 * Handles delivering a distributed event to a job that originated on another
 * rserver cluster node that needs to be sent to a local session on this node.
 */
void sendDistributedEventsRpc(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;

   auto onError = boost::bind(onLauncherRpcError, pConnection, _1);

   std::string jobId = pConnection->request().queryParamValue("jobId");
   if (jobId.empty())
   {
      onError(systemError(boost::system::errc::protocol_error, ERROR_LOCATION));
      return;
   }

   // Used to return an error to the client in the unlikely event we find the
   // endpoint on another node in the cluster even after the retry
   auto onStaleEndpointGiveup = [=]()
   {
      LOG_ERROR_MESSAGE("Found stale endpoint for sendJobSessionRequestRpc");
      onError(
          systemError(boost::system::errc::connection_refused, ERROR_LOCATION));
   };

   auto onResponse = [=](const core::http::Response& response)
   {
      LOG_DEBUG_MESSAGE("In sendJobSessionRequestRpc response with status: " +
                        std::to_string(response.statusCode()));

      pConnection->writeResponse(response);
   };

   auto onComplete = [=](const rstudio::job_launcher::impls::JobPtr& pJob)
   {
      // Used to signal that the sendJobSessionRequest found the endpoint is on
      // a different node in the cluster so we need to re-proxy the request in
      // the load balancer.
      auto onStaleEndpoint = [=]()
      {
         http::Request request;
         request.assign(pConnection->request());
         request.setUri(kDistributedEventsEndpoint);

         Error staleError = job_launcher::sendJobSessionRequest(
             request, pJob, onResponse, onError, onStaleEndpointGiveup);
         if (staleError)
            onError(staleError);
      };

      if (!pJob)
      {
         pConnection->response().setStatusCode(http::status::NotFound);
         pConnection->writeResponse();
         return;
      }

      std::string jobSessionId;
      Error error = getSessionIdFromJob(pJob, &jobSessionId);
      if (error)
      {
         pConnection->response().setStatusCode(http::status::NotFound);
         pConnection->writeResponse();
         return;
      }

      http::Request request;
      request.assign(pConnection->request());
      // We're proxying the distributed event request as it came to the server's
      // endpoint but need to swap this RPC request's URI for the session's
      // distributed events URI.
      request.setUri(kDistributedEventsEndpoint);

      Error jobError = job_launcher::sendJobSessionRequest(
          request, pJob, onResponse, onError, onStaleEndpoint);
      if (jobError)
         onError(jobError);
   };

   Error error =
       launcherClient()->getJobState(jobId, {}, username, onComplete, onError);
   if (error)
   {
      error.addProperty(
          "description",
          "Error in sendJobSessionRequestRpc - failed to getJob state");
      LOG_ERROR(error);
      onError(error);
   }
}

void handleSessionRpcRequest(
    boost::shared_ptr<core::http::Request> pRequest,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    const std::string& rpcMethod,
    const std::string& sessionId,
    const std::string& requestUsername,
    const bool retry,
    http::ResponseHandler onResponse,
    http::ErrorHandler onError)
{
   auto onProxyError = [=](const core::Error& error)
   {
      // The other rserver discovered that the session job is no longer on that
      // node so need to clear our caches and retry
      if (error.getCode() == load_balancer::kProxyRejectStatusCode)
      {
         LOG_DEBUG_MESSAGE(
             "Error from proxy response - retrying job session request");

         if (retry)
         {
            removeSessionCaches(sessionId, requestUsername);

            handleSessionRpcRequest(pRequest,
                                    pConnection,
                                    rpcMethod,
                                    sessionId,
                                    requestUsername,
                                    false,
                                    onResponse,
                                    onError);

            return;
         }
         else
            LOG_DEBUG_MESSAGE("Not retrying job session request");
      }
      onError(error);
   };

   // For local launcher sessions, we may need to proxy this to another rserver
   // in the cluster
   if (load_balancer::proxySessionRpcRequest(
           pRequest, sessionId, requestUsername, onResponse, onProxyError))
   {
      return;
   }

   LOG_DEBUG_MESSAGE("Forwarding rpcMethod: " + rpcMethod + " to " + requestUsername + ":" + sessionId);

   forwardRpcToSession(pConnection,
                       sessionId,
                       rpcMethod,
                       requestUsername,
                       onResponse,
                       onError,
                       boost::bind(handleSessionRpcRequest,
                                   pRequest,
                                   pConnection,
                                   rpcMethod,
                                   sessionId,
                                   requestUsername,
                                   false,
                                   onResponse,
                                   onError));
}

// forwards an RPC bound for a launcher session
void handleSessionRpc(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   const http::Request& request = pConnection->request();

   if (!validateRpcRequest(pConnection))
      return;

   // read the session routing information from the request
   std::string rpcMethod;
   std::string sessionId;
   std::string requestUsername;
   if (!getRequestParams(request, &rpcMethod, &sessionId, &requestUsername))
   {
      LOG_WARNING_MESSAGE("Invalid Job Launcher Session RPC received: " +
                          request.debugInfo());
      pConnection->response().setStatusCode(http::status::BadRequest);
      pConnection->writeResponse();
      return;
   }

   if (!validateLauncherRpcAuth(pConnection, username, requestUsername))
      return;

   http::ResponseHandler onResponse = [=](const http::Response& response)
   {
      sessionManager().removePendingSessionLaunch(requestUsername, sessionId);
      pConnection->writeResponse(response);
   };

   http::ErrorHandler onError = [=](const core::Error& error)
   {
      LOG_DEBUG_MESSAGE("Session rpc error: " + error.asString() +
                        ". Removing session caches");

      removeSessionCaches(sessionId, requestUsername);

      onLauncherRpcError(pConnection, error);
   };

   boost::shared_ptr<http::Request> pRequest =
       boost::make_shared<http::Request>();
   pRequest->assign(pConnection->request());

   using namespace server::session_proxy::overlay;
   SessionJobInfo jobInfo;
   bool hasCachedJobInfo =
       getCachedSessionJobInfo(sessionId, requestUsername, &jobInfo);

   handleSessionRpcRequest(pRequest,
                           pConnection,
                           rpcMethod,
                           sessionId,
                           requestUsername,
                           hasCachedJobInfo,
                           onResponse,
                           onError);
}

core::Result<std::string>
parseLauncherErrorMessage(const std::string& jsonPayload)
{
   // As of 2/2024 the response body is JSON of this form:
   // {"errorCode":2,"message":"Could not find or access container image at
   // /home/dan/images/123"}

   // Parse it and extract the "message" portion.
   json::Object jsObj;
   auto error = jsObj.parse(jsonPayload);
   if (error)
   {
      return core::Unexpected(error);
   }
   auto it = jsObj.find("message");
   if (it != jsObj.end())
   {
      return (*it).getValue().getString();
   }
   else
   {
      return core::Unexpected(
          core::Error(boost::system::errc::no_such_file_or_directory,
                      "message payload not found",
                      ERROR_LOCATION));
   }
}

// Internally the Launcher maps internal error codes to http response codes as
// described below
// Source of truth:
// https://github.com/rstudio/launcher/blob/92e2b0ad9249bd8f0987d593557bb66cbaf3da36/src/cpp/job_launcher/LauncherApi.cpp#L167
// InvalidResponse, UnknownError, JobControlFailure -> 500
// RequestNotSupported -> 501
// JobNotFound, JobOutputNotFound -> 404
// InvalidRequest -> 400
// PluginRestarted, Timeout -> 503
// JobNotRunning, InvalidJobState -> 409
// (all other errors) -> 500
Error handleOnLaunchError(const http::Response& response)
{
   switch (response.statusCode())
   {
   case http::status::Ok:
      LOG_WARNING_MESSAGE(
          "Called error handling function when HTTP status is 200.");
      return Success();
   case http::status::BadRequest:
      // Bad request means we sent an invalid job configuration to the Launcher.
      // Pass the Launcher's explanation up to the user.
      {
         // The response body payload is in JSON format with several fields;
         // we're only interested in the "message" one.
         auto userMessage =
             parseLauncherErrorMessage(response.body())
                 .value_or(
                     "An error occurred while submitting this job. Please "
                     "consult the Job Launcher's logs for additional details. "
                     "https://docs.posit.co/ide/server-pro/user/"
                     "posit-workbench/guide/"
                     "session-management.html#troubleshooting");

         return systemError(boost::system::errc::invalid_argument,
                            userMessage,
                            ERROR_LOCATION);
      }
   default:
      // Something else went wrong. Fall back on the generic error response.
      auto genericError =
          systemError(boost::system::errc::protocol_error,
                      "The Launcher is not properly configured. Please "
                      "contact your system administrator. "
                      "https://docs.posit.co/ide/server-pro/user/"
                      "posit-workbench/guide/"
                      "session-management.html#troubleshooting",
                      ERROR_LOCATION);

      genericError.addProperty("generic launcher error", true);
      return genericError;
   }
}

void launchSessionResponseHandler(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    bool launched,
    const Error& error)
{
   if (error)
   {
      json::setJsonRpcError(error, &(pConnection->response()));
      pConnection->writeResponse();
   }
   else
   {
      json::setJsonRpcResult(launched, &pConnection->response());
      pConnection->writeResponse();
   }
}

void launchSession(const std::string& username,
                   boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   http::Response& response = pConnection->response();

   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   // read request params
   std::string sessionUrl;
   std::string requestUsername;

   Error error = json::readObject(jsonRequest.kwparams,
                                  "session_url",
                                  sessionUrl,
                                  "username",
                                  requestUsername);
   if (error)
   {
      json::setJsonRpcError(error, &response);
      pConnection->writeResponse();
      return;
   }

   // validate username
   if (!validateLauncherRpcAuth(pConnection, username, requestUsername))
      return;

   // turn the URL into a session scope
   r_util::SessionScope scope;
   parseSessionUrl(sessionUrl, &scope, nullptr, nullptr);
   r_util::SessionContext context(username, scope);

   bool shouldBalance = true;
   // Get cluster type for load balancing optimization
   // Revert to attempting to load balance if anything goes wrong
   LaunchParameters launchParams;
   auto paramIter = jsonRequest.kwparams.find("launch_parameters");
   if (paramIter != jsonRequest.kwparams.end() &&
       (*paramIter).getValue().isObject())
   {
      Error error = LaunchParameters::fromJson(
          (*paramIter).getValue().getObject(), &launchParams);
      if (!error)
      {
         std::string clusterType;
         error = getTypeForClusterName(launchParams.cluster(), clusterType);
         if (error)
         {
            LOG_DEBUG_MESSAGE(
                "Error getting cluster type from cache for cluster: " +
                launchParams.cluster() + ". " + error.asString());
         }
         else if (!isLocalClusterType(clusterType))
         {
            if (!gatekeeper::isFeatureAllowed(
                    core::gatekeeper::OffHostExecution, &error))
            {
               // It should be impossible to get to this point, because we
               // shouldn't have started up with an invalid configuration, but
               // just in case we did, we'll log an error and return an error
               error.addProperty("licenseError",
                                 static_cast<int>(json::errc::InvalidLicense));
               LOG_ERROR(error);
               launchSessionResponseHandler(
                   username, pConnection, false, error);
               return;
            }
            shouldBalance = false;
            LOG_DEBUG_MESSAGE(
                "Sending job launcher request directly to cluster: " +
                launchParams.cluster());
         }
      }
   }

   // Clusters like Kubernetes can load balance themselves, so to save ourselves
   // some work we only attempt to load balance the new session if we're about
   // to use the Local plugin.
   if (load_balancer::isLoadBalanced() && shouldBalance)
   {
      // load balance this session launch via configured balance strategy
      if (load_balancer::balanceRequest(pConnection, context))
      {
         // if we got here, that means we're forwarding this to some other load
         // balancer node to take care of - otherwise, we need to handle the
         // request ourself
         return;
      }
   }
   sendLaunchSession(username,
                     pConnection,
                     context,
                     jsonRequest,
                     launchSessionResponseHandler);
}

void stopSession(bool killSession,
                 const std::string& username,
                 boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   http::Response& response = pConnection->response();

   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   // read request params
   std::string sessionId;
   std::string requestUsername;
   Error error =
       json::readParams(jsonRequest.params, &sessionId, &requestUsername);
   if (error)
   {
      json::setJsonRpcError(error, &response);
      pConnection->writeResponse();
      return;
   }

   if (!validateLauncherRpcAuth(pConnection, username, requestUsername))
      return;

   LOG_DEBUG_MESSAGE("Stopping session from rpc request for: " + username +
                     " id: " + sessionId);

   markSessionAsShuttingDown(sessionId, requestUsername);

   auto onComplete = [=]()
   {
      json::JsonRpcResponse response;
      response.setField("success", true);

      json::setJsonRpcResult(true, &pConnection->response());
      pConnection->writeResponse();
   };

   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);

   // get the job for the session
   error = launcherClient()->getSessionJob(
       sessionId,
       requestUsername,
       true,
       false,
       [=](const rstudio::job_launcher::impls::JobPtr& pJob)
       {
          using namespace rstudio::job_launcher;

          // Jobs that haven't started yet we cancel, while those that have get
          // a SIGKILL equivalent (if requested).
          bool jobRunning = (pJob->status == impls::Job::Status::Running);
          if (!jobRunning || killSession)
          {
             launcherClient()->commandJob(pJob->id,
                                          requestUsername,
                                          jobRunning
                                              ? client::JobOperationKill
                                              : client::JobOperationCancel,
                                          onComplete,
                                          onError);
             return;
          }

          // Otherwise we gracefully shut down the session. For RStudio Pro this
          // means sending an "abort" RPC call; for others we use a SIGTERM
          // equivalent.
          if (!pJob->hasTag(kLauncherJupyterSessionTag) &&
              !pJob->hasTag(kLauncherVSCodeSessionTag) &&
              !pJob->hasTag(kLauncherPositronSessionTag))
          {
             // send abort session RPC
             core::json::Array params;
             params.push_back(json::Value(sessionId));
             params.push_back(json::Value(requestUsername));

             // this call gets re-routed back through this module,
             // but invoking this helper method is easier and reduces code
             // duplication as opposed to just invoking forwardRpcToSession
             // ourselves
             server_core::sessions::sendMethodToLauncherSession(
                 pConnection->ioContext(),
                 sessionId,
                 requestUsername,
                 "abort",
                 params,
                 pConnection->request().headerValue(kServerRpcSecretHeader),
                 boost::bind<void>(onComplete),
                 onError);
          }
          else
          {
             launcherClient()->commandJob(pJob->id,
                                          requestUsername,
                                          client::JobOperationStop,
                                          onComplete,
                                          onError);

             // need to send in the full-length session ids
             // sessionId is sent in as the short (8 char) version
             core::system::User user;
             auto error = core::system::User::getUserFromIdentifier(
                 requestUsername, user);
             if (error)
             {
                error.addProperty(
                    "description",
                    "Error encountered during cleanup of Code server session " +
                        sessionId +
                        ", while finding the userId for the user: " +
                        requestUsername);
                LOG_ERROR(error);
                return;
             }
             if (pJob->hasTag(kLauncherVSCodeSessionTag))
             {
                r_util::ProjectId project(kVSCodeId, user.getUserId());
                auto scope =
                    r_util::SessionScope::fromProjectId(project, sessionId);
                vscode::clearSessionState(scope.sessionId());
             }
             else if (pJob->hasTag(kLauncherPositronSessionTag))
             {
                r_util::ProjectId project(kPositronId, user.getUserId());
                auto scope =
                    r_util::SessionScope::fromProjectId(project, sessionId);
                positron::clearSessionState(scope.sessionId());
             }
          }
       },
       [=](const Error& error)
       {
          if (error.getCode() ==
              rstudio::job_launcher::client::errc::ObjectNotFound)
          {
             // if the session job was not found, we will tell the client via
             // the false result
             json::setJsonRpcResult(false, &pConnection->response());
             pConnection->writeResponse();
             return;
          }

          onError(error);
       });

   if (error)
   {
      onError(error);
      return;
   }
}

void killAllSessions(const std::string& username,
                     boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   http::Response& response = pConnection->response();

   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   // read request params
   std::string requestUsername;
   Error error = json::readParams(jsonRequest.params, &requestUsername);
   if (error)
   {
      json::setJsonRpcError(error, &response);
      pConnection->writeResponse();
      return;
   }

   if (!validateLauncherRpcAuth(pConnection, username, requestUsername))
      return;

   auto onComplete = [=]()
   {
      json::JsonRpcResponse response;
      response.setField("success", true);

      json::setJsonRpcResult(true, &pConnection->response());
      pConnection->writeResponse();
   };

   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);

   // get all session jobs
   error = launcherClient()->getJobs(
       {"id", "status"},
       {"Pending", "Running"},
       {kLauncherRSessionTag},
       requestUsername,
       [=](const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
       {
          boost::shared_ptr<std::atomic_uint> numComplete =
              boost::make_shared<std::atomic_uint>(0);

          auto onKillJobComplete = [=]()
          {
             (*numComplete)++;

             if (*numComplete == jobs.size())
             {
                // all kills have completed
                onComplete();
             }
          };

          if (jobs.size() == 0)
          {
             onComplete();
             return;
          }

          for (const rstudio::job_launcher::impls::JobPtr& pJob : jobs)
          {
             bool jobRunning =
                 (pJob->status ==
                  rstudio::job_launcher::impls::Job::Status::Running);
             std::string operation =
                 (jobRunning
                      ? rstudio::job_launcher::client::JobOperationKill
                      : rstudio::job_launcher::client::JobOperationCancel);

             launcherClient()->commandJob(pJob->id,
                                          requestUsername,
                                          operation,
                                          onKillJobComplete,
                                          onError);
          }
       },
       onError);

   if (error)
   {
      onError(error);
      return;
   }
}

void suspendAllSessions(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   http::Response& response = pConnection->response();

   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   // read request params
   bool force = false;
   std::string requestUsername;
   Error error = json::readParams(jsonRequest.params, &force, &requestUsername);
   if (error)
   {
      json::setJsonRpcError(error, &response);
      pConnection->writeResponse();
      return;
   }

   if (!validateLauncherRpcAuth(pConnection, username, requestUsername))
      return;

   auto onComplete = [=]()
   {
      json::JsonRpcResponse response;
      response.setField("success", true);

      json::setJsonRpcResult(true, &pConnection->response());
      pConnection->writeResponse();
   };

   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);

   // get all session jobs
   error = launcherClient()->getJobs(
       {"id", "status", "tags"},
       {"Running"},
       {kLauncherRSessionTag},
       requestUsername,
       [=](const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
       {
          boost::shared_ptr<std::atomic_uint> numComplete =
              boost::make_shared<std::atomic_uint>(0);

          auto onSuspendComplete = [=]()
          {
             (*numComplete)++;

             if (*numComplete == jobs.size())
             {
                // all suspends have completed
                onComplete();
             }
          };

          if (jobs.size() == 0)
          {
             onComplete();
             return;
          }

          json::Array params;
          params.push_back(json::Value(force));

          for (const rstudio::job_launcher::impls::JobPtr& pJob : jobs)
          {
             std::string sessionId;
             Error error = getSessionIdFromJob(pJob, &sessionId);
             if (error)
             {
                LOG_ERROR(error);
                continue;
             }

             // note: this call is rerouted through this module
             // but it reduces boilerplate
             server_core::sessions::sendMethodToLauncherSession(
                 pConnection->ioContext(),
                 sessionId,
                 requestUsername,
                 "suspend_session",
                 params,
                 pConnection->request().headerValue(kServerRpcSecretHeader),
                 boost::bind<void>(onSuspendComplete),
                 onError);
          }
       },
       onError);

   if (error)
   {
      onError(error);
      return;
   }
}

void getSessions(const std::string& username,
                 boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   http::Response& response = pConnection->response();

   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   // read request params
   json::Array requestStatuses;
   json::Array requestFields;
   std::string requestUsername;
   Error error = json::readParams(
       jsonRequest.params, &requestStatuses, &requestFields, &requestUsername);
   if (error)
   {
      json::setJsonRpcError(error, &response);
      pConnection->writeResponse();
      return;
   }

   std::vector<std::string> statuses;
   if (!requestStatuses.toVectorString(statuses))
   {
      json::setJsonRpcError(json::errors::typeMismatch(requestStatuses,
                                                       json::Type::ARRAY,
                                                       ERROR_LOCATION),
                            &response);
      pConnection->writeResponse();
      return;
   }

   std::vector<std::string> fields;
   if (!requestFields.toVectorString(fields))
   {
      json::setJsonRpcError(json::errors::typeMismatch(requestFields,
                                                       json::Type::ARRAY,
                                                       ERROR_LOCATION),
                            &response);
      pConnection->writeResponse();
      return;
   }

   if (!validateLauncherRpcAuth(pConnection, username, requestUsername))
      return;

   auto onComplete = [=](const json::Array& sessionsArray)
   {
      json::JsonRpcResponse response;
      response.setField("sessions", sessionsArray);
      response.setResult(true);

      json::setJsonRpcResponse(response, &pConnection->response());
      pConnection->writeResponse();
   };

   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);

   getLauncherSessions(requestUsername, fields, statuses, onComplete, onError);
}

/*
 * Used by the vscode browser hook rsLoginCheck.js to poll the job launcher
 * status of a given session. It also will provide a 401 error if the user gets
 * logged out. Example input JSON: {method:"session_status", params: ["123"]}
 * and output JSON: {result:true/false, status:"Running"}
 */
void sessionStatusRpc(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   http::Response& response = pConnection->response();

   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
   {
      LOG_DEBUG_MESSAGE("Session status rpc validate failed");
      return;
   }

   // read request params
   std::string sessionId;
   Error error = json::readParams(jsonRequest.params, &sessionId);

   if (error)
   {
      LOG_DEBUG_MESSAGE("Session status rpc request error: " +
                        error.asString());

      json::setJsonRpcError(error, &response);
      pConnection->writeResponse();
      return;
   }

   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);

   // get the job for the session
   error = launcherClient()->getSessionJob(
       sessionId,
       username,
       true,
       false,
       [=](const rstudio::job_launcher::impls::JobPtr& pJob)
       {
          json::setJsonRpcResult(true, &pConnection->response());
          json::JsonRpcResponse response;
          response.setField("status", pJob->status);
          response.setResult(true);

          json::setJsonRpcResponse(response, &pConnection->response());
          pConnection->writeResponse();
       },
       [=](const Error& error)
       {
          if (error.getCode() ==
              rstudio::job_launcher::client::errc::ObjectNotFound)
          {
             // if the session job was not found, we will tell the client via
             // the false result
             json::setJsonRpcResult(false, &pConnection->response());
             pConnection->writeResponse();
             return;
          }

          onError(error);
       });

   if (error)
   {
      onError(error);
      return;
   }
}

void markSupportedClusters(
    const std::vector<std::string>& supportedRClusters,
    const std::vector<std::string>& supportedJupyterClusters,
    const std::vector<std::string>& supportedVSCodeClusters,
    const std::vector<std::string>& supportedPositronClusters,
    const std::string& jsonAttributeName,
    json::Array& clusters)
{
   for (const json::Value& val : clusters)
   {
      if (!val.isObject())
      {
         LOG_ERROR_MESSAGE("Invalid cluster json received: " + val.write());
         continue;
      }

      json::Object clusterObj = val.getObject();

      std::string name;
      Error error = json::readObject(clusterObj, "name", name);

      bool rSupported = false;
      bool jupyterSupported = false;
      bool vscodeSupported = false;
      bool positronSupported = false;

      if (error)
         LOG_ERROR(error);
      else
      {
         rSupported = supportedRClusters.empty() ||
                      std::find(supportedRClusters.begin(),
                                supportedRClusters.end(),
                                name) != supportedRClusters.end();
         jupyterSupported = supportedJupyterClusters.empty() ||
                            std::find(supportedJupyterClusters.begin(),
                                      supportedJupyterClusters.end(),
                                      name) != supportedJupyterClusters.end();
         vscodeSupported = supportedVSCodeClusters.empty() ||
                           std::find(supportedVSCodeClusters.begin(),
                                     supportedVSCodeClusters.end(),
                                     name) != supportedVSCodeClusters.end();
         positronSupported = supportedPositronClusters.empty() ||
                             std::find(supportedPositronClusters.begin(),
                                       supportedPositronClusters.end(),
                                       name) != supportedPositronClusters.end();
      }

      if (!clusterObj.hasMember("workbenches"))
         clusterObj["workbenches"] = json::Object();

      json::Object workbenches = clusterObj["workbenches"].getObject();

      if (options().getOverlayOption(kRStudioProSessionsEnabled) == "1")
      {
         if (!workbenches.hasMember(kWorkbenchRStudio))
            workbenches[kWorkbenchRStudio] = json::Object();

         json::Object rstudioWorkbench =
             workbenches[kWorkbenchRStudio].getObject();
         rstudioWorkbench[jsonAttributeName] = rSupported;
      }

      if (jupyter::options().labsEnabled())
      {
         if (!workbenches.hasMember(kWorkbenchJupyterLab))
            workbenches[kWorkbenchJupyterLab] = json::Object();

         json::Object workbench = workbenches[kWorkbenchJupyterLab].getObject();
         workbench[jsonAttributeName] = jupyterSupported;
      }

      if (jupyter::options().notebooksEnabled())
      {
         if (!workbenches.hasMember(kWorkbenchJupyterNotebook))
            workbenches[kWorkbenchJupyterNotebook] = json::Object();

         json::Object workbench =
             workbenches[kWorkbenchJupyterNotebook].getObject();
         workbench[jsonAttributeName] = jupyterSupported;
      }

      if (vscode::options().enabled())
      {
         if (!workbenches.hasMember(kWorkbenchVSCode))
            workbenches[kWorkbenchVSCode] = json::Object();

         json::Object workbench = workbenches[kWorkbenchVSCode].getObject();
         workbench[jsonAttributeName] = vscodeSupported;
      }

      if (positron::options().enabled())
      {
         if (!workbenches.hasMember(kWorkbenchPositron))
            workbenches[kWorkbenchPositron] = json::Object();

         json::Object workbench = workbenches[kWorkbenchPositron].getObject();
         workbench[jsonAttributeName] = positronSupported;
      }
   }
}

void markInteractiveSessionClusters(json::Array& clusters)
{
   std::string listedClusters =
       options().getOverlayOption(kLauncherSessionsClusters);
   std::vector<std::string> supportedClusters;
   if (!listedClusters.empty())
      boost::algorithm::split(
          supportedClusters, listedClusters, boost::is_any_of(","));

   markSupportedClusters(
       supportedClusters,
       // Historically admins could set Jupyter and VS
       // Code-specific settings for this, but there is no
       // longer a known usecase for any such IDE-specific
       // setting. So we use the global list by default, but
       // allow the old IDE settings for backwards
       // compatibility.
       jupyter::sessionClusters().empty() ? supportedClusters
                                          : jupyter::sessionClusters(),
       vscode::sessionClusters().empty() ? supportedClusters
                                         : vscode::sessionClusters(),
       positron::sessionClusters().empty() ? supportedClusters
                                           : positron::sessionClusters(),
       "supports_interactive_sessions",
       clusters);
}

void markAdhocJobsClusters(json::Array& clusters)
{
   std::string listedClusters =
       options().getOverlayOption(kLauncherAdhocJobsClusters);
   std::vector<std::string> supportedClusters;
   if (!listedClusters.empty())
      boost::algorithm::split(
          supportedClusters, listedClusters, boost::is_any_of(","));

   markSupportedClusters(supportedClusters,
                         // Historically there was a Jupyter-specific setting,
                         // though it was never documented and it is unlikely
                         // that anyone ever used it. So we use the global list
                         // by default, but allow the old IDE setting for
                         // backwards compatibility.
                         jupyter::adhocClusters().empty()
                             ? supportedClusters
                             : jupyter::adhocClusters(),
                         // VS Code never had its own setting.
                         supportedClusters,
                         supportedClusters,
                         "supports_adhoc_jobs",
                         clusters);
}

void markAllowedContainerImages(
    const std::set<std::string>& sessionImages,
    const std::set<std::string>& adhocImages,
    const std::set<std::string>& jupyterSessionImages,
    const std::set<std::string>& jupyterAdhocImages,
    const std::set<std::string>& vscodeSessionImages,
    const std::set<std::string>& positronSessionImages,
    json::Array& clusters)
{
   for (const json::Value& val : clusters)
   {
      if (!val.isObject())
      {
         LOG_ERROR_MESSAGE("Invalid cluster json received: " + val.write());
         continue;
      }

      json::Object clusterObj = val.getObject();

      json::Array images;
      Error error =
          json::getOptionalParam(clusterObj, "images", json::Array(), &images);
      if (error)
      {
         LOG_ERROR(error);
         continue;
      }

      json::Array newImages;
      for (const json::Value imageVal : images)
      {
         if (!imageVal.isString())
         {
            LOG_ERROR_MESSAGE("Invalid image json received: " +
                              imageVal.write());
            continue;
         }

         std::string image = imageVal.getString();
         bool supportsRSessions =
             (sessionImages.empty() || sessionImages.count(image) > 0);
         bool supportsRAdhoc =
             (adhocImages.empty() || adhocImages.count(image) > 0);
         bool supportsJupyterSessions = (jupyterSessionImages.empty() ||
                                         jupyterSessionImages.count(image) > 0);
         bool supportsJupyterAdhoc = (jupyterAdhocImages.empty() ||
                                      jupyterAdhocImages.count(image) > 0);
         bool supportsVsCodeSessions = (vscodeSessionImages.empty() ||
                                        vscodeSessionImages.count(image) > 0);
         bool supportsPositronSessions =
             (positronSessionImages.empty() ||
              positronSessionImages.count(image) > 0);

         // construct a new image object for each image entry that contains
         // information about the supported job types for that image
         json::Object imageObj;
         imageObj["image"] = image;

         json::Object workbenches;

         json::Object rWorkbench;
         rWorkbench["supports_interactive_sessions"] = supportsRSessions;
         rWorkbench["supports_adhoc_jobs"] = supportsRAdhoc;
         workbenches[kWorkbenchRStudio] = rWorkbench;

         if (jupyter::options().labsEnabled() ||
             jupyter::options().notebooksEnabled())
         {
            json::Object jupyterWorkbench;
            jupyterWorkbench["supports_interactive_sessions"] =
                supportsJupyterSessions;
            jupyterWorkbench["supports_adhoc_jobs"] = supportsJupyterAdhoc;

            if (jupyter::options().labsEnabled())
               workbenches[kWorkbenchJupyterLab] = jupyterWorkbench;
            if (jupyter::options().notebooksEnabled())
               workbenches[kWorkbenchJupyterNotebook] = jupyterWorkbench;
         }

         if (vscode::options().enabled())
         {
            json::Object vscodeWorkbench;
            vscodeWorkbench["supports_interactive_sessions"] =
                supportsVsCodeSessions;
            vscodeWorkbench["supports_adhoc_jobs"] = false;
            workbenches[kWorkbenchVSCode] = vscodeWorkbench;
         }

         if (positron::options().enabled())
         {
            json::Object positronWorkbench;
            positronWorkbench["supports_interactive_sessions"] =
                supportsPositronSessions;
            positronWorkbench["supports_adhoc_jobs"] = false;
            workbenches[kWorkbenchPositron] = positronWorkbench;
         }

         imageObj["workbenches"] = workbenches;
         newImages.push_back(imageObj);
      }

      clusterObj["images"] = newImages;
   }
}

void markRuntimes(
   json::Array& clusters)
{
   // loop through each cluster
   for (const json::Value& val : clusters) {
      if (!val.isObject())
      {
         LOG_ERROR_MESSAGE("Invalid cluster json received: " + val.write());
         continue;
      }

      // get cluster name
      json::Object clusterObj = val.getObject();
      std::string clusterName;
      Error error = json::readObject(clusterObj, "name", clusterName);
      if (error)
      {
         LOG_ERROR_MESSAGE("Failed to read cluster name: " + error.asString());
         continue;
      }

      // query the runtimes specific to this cluster
      auto runtimesResult = runtimeStore().listRuntimes(clusterName, boost::none);
      if (!runtimesResult) {
         LOG_ERROR_MESSAGE("Failed to fetch runtimes for cluster " + clusterName + ": " +
                          runtimesResult.error().asString());
         continue;
      }

      // convert each runtime to JSON and add to cluster
      json::Array runtimes;
      for (const Runtime& runtime : runtimesResult.value()) {
         core::Result<json::Object> jsonResult = runtimeToJson(runtime);
         if (!jsonResult) {
            LOG_ERROR_MESSAGE("Failed to convert runtime to JSON: " + jsonResult.error().asString());
            continue;
         }
         runtimes.push_back(jsonResult.value());
      }

      // Add the runtimes array to the cluster object
      clusterObj["runtimes"] = runtimes;
   }
}

// pre-declared after refactor for diffing
void handleLauncherInfo(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    bool jsonRpcResponse);

// Only works with JSON Rpc requests and returns results with info at the
// top-level as expected by the homepage, not proper json-rpc as used in the
// workbench-api
void getLauncherInfo(const std::string& username,
                     boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   handleLauncherInfo(username, pConnection, false);
}

// This version allows either GET or POST requests for flexibility in the
// workbench api and supports proper JSON RPC response objects
void handleLauncherInfo(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    bool jsonRpcResponse)
{
   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);

   auto onComplete = [=](const json::Object& info)
   {
      json::Array clusters;
      json::Object version;

      Error error =
          json::readObject(info, "clusters", clusters, "version", version);
      if (error)
      {
         onError(error);
         return;
      }

      markInteractiveSessionClusters(clusters);
      markAdhocJobsClusters(clusters);

      markAllowedContainerImages(
          job_launcher::getConfiguredSessionContainerImages(),
          job_launcher::getConfiguredAdhocJobContainerImages(),
          jupyter::sessionContainerImages(),
          jupyter::adhocJobContainerImages(),
          vscode::sessionContainerImages(),
          positron::sessionContainerImages(),
          clusters);

      markRuntimes(clusters);

      json::JsonRpcResponse response;
      json::Object responseObj;
      if (jsonRpcResponse)
      {
         responseObj["clusters"] = clusters;
         responseObj["version"] = version;
      }
      else
      {
         response.setField("clusters", clusters);
         response.setField("version", version);
      }

      json::Object rLang;
      rLang["name"] = "R";
      rLang["available"] = !r_versions::getCachedVersions().empty();

      json::Object jupyterLab;
      jupyterLab["name"] = "Jupyter";
      jupyterLab["available"] = jupyter::validInstallation();

      json::Object jupyterNotebook;
      jupyterNotebook["name"] = "Jupyter";
      jupyterNotebook["available"] = jupyter::validInstallation();

      json::Object vsCode;
      vsCode["name"] = "code-server";
      vsCode["available"] = vscode::validInstallation();

      json::Object positron;
      positron["name"] = "Positron";
      positron["available"] = positron::validInstallation();

      json::Object workbenches;

      if (options().getOverlayOption(kRStudioProSessionsEnabled) == "1")
      {
         json::Object rWorkbench;
         rWorkbench["default_cluster"] =
             getServerStringOption(kLauncherDefaultCluster);
         rWorkbench["default_image"] =
             getServerStringOption(kLauncherSessionsContainerImage);
         rWorkbench["allow_insecure_context"] = true;
         rWorkbench["lang"] = rLang;
         workbenches[kWorkbenchRStudio] = rWorkbench;
      }

      if (jupyter::options().labsEnabled() ||
          jupyter::options().notebooksEnabled())
      {
         json::Object jupyterWorkbench;
         jupyterWorkbench["default_cluster"] =
             jupyter::options().defaultSessionCluster();
         if (jupyter::options().defaultSessionCluster().empty())
         {
            // Fall back to the global default if unset.
            jupyterWorkbench["default_cluster"] =
                getServerStringOption(kLauncherDefaultCluster);
         }
         jupyterWorkbench["default_image"] =
             jupyter::options().defaultSessionContainerImage();
         jupyterWorkbench["allow_insecure_context"] = true;

         if (jupyter::options().labsEnabled())
         {
            workbenches[kWorkbenchJupyterLab] = jupyterWorkbench;
            workbenches[kWorkbenchJupyterLab].getObject()["lang"] = jupyterLab;
         }
         if (jupyter::options().notebooksEnabled())
         {
            workbenches[kWorkbenchJupyterNotebook] = jupyterWorkbench;
            workbenches[kWorkbenchJupyterNotebook].getObject()["lang"] =
                jupyterNotebook;
         }
      }

      if (vscode::options().enabled())
      {
         json::Object vscodeWorkbench;
         vscodeWorkbench["default_cluster"] =
             vscode::options().defaultSessionCluster();
         if (vscode::options().defaultSessionCluster().empty())
         {
            // Fall back to the global default if unset.
            vscodeWorkbench["default_cluster"] =
                getServerStringOption(kLauncherDefaultCluster);
         }
         vscodeWorkbench["default_image"] =
             vscode::options().defaultSessionContainerImage();
         vscodeWorkbench["lang"] = vsCode;
         vscodeWorkbench["allow_insecure_context"] =
             getServerBoolOption(kWorkbenchesAllowInsecureContext);
         workbenches[kWorkbenchVSCode] = vscodeWorkbench;
      }

      if (positron::options().enabled())
      {
         json::Object positronWorkbench;
         positronWorkbench["default_cluster"] =
             positron::options().defaultSessionCluster();
         if (positron::options().defaultSessionCluster().empty())
         {
            // Fall back to the global default if unset.
            positronWorkbench["default_cluster"] =
                getServerStringOption(kLauncherDefaultCluster);
         }
         positronWorkbench["default_image"] =
             positron::options().defaultSessionContainerImage();
         positronWorkbench["lang"] = positron;
         positronWorkbench["allow_insecure_context"] =
             getServerBoolOption(kWorkbenchesAllowInsecureContext);
         workbenches[kWorkbenchPositron] = positronWorkbench;
      }

      if (jsonRpcResponse)
      {
         responseObj["workbenches"] = workbenches;
         response.setResult(responseObj);
      }
      else
      {
         response.setField("workbenches", workbenches);
         response.setResult(true);
      }

      json::setJsonRpcResponse(response, &pConnection->response());

      LOG_DEBUG_MESSAGE("Sending response for launcher get_info request: " + pConnection->request().debugInfoResponse(pConnection->response()));

      pConnection->writeResponse();
   };

   LOG_DEBUG_MESSAGE("Begin launcher get_info request: " + pConnection->request().debugInfo());
   Error error = launcherClient()->getInfo(username, onComplete, onError);
   if (error)
   {
      onError(error);
      return;
   }
}

void submitJob(const std::string& username,
               boost::shared_ptr<core::http::AsyncConnection> pConnection,
               const json::Object& job,
               bool applyConfigSettings,
               bool jsonRpcResponse,
               bool isAudited = false,
               rstudio::job_launcher::client::GetJobCompletionHandler jobCompletionHandler = rstudio::job_launcher::client::GetJobCompletionHandler()
            )
{
   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);
   http::ErrorHandler onAuditedJobsError =
       boost::bind(onAuditedJobsRpcError, pConnection, _1);

   rstudio::job_launcher::impls::JobPtr pJob;
   Error error = rstudio::job_launcher::impls::Job::fromJson(job, &pJob);
   if (error)
   {
      onError(error);
      return;
   }
   
   // Add an auth cookie with a generously-long lifetime to the job so that it
   // can make RPC calls.
   std::string uuid = core::system::generateUuid();
   http::Cookie rpcCookie = server::session::rpc_refresh::sessionRefreshTokenManager()
      .createRpcCookie(username, 
                       uuid,    
                       boost::posix_time::time_duration(24 * 7, 0, 0, 0));
   addRpcEnvVars(rpcCookie, pJob->environment);

   // Set product environment variables
   pJob->environment.push_back({kRstudioProductEnvVar, kProductName});
   pJob->environment.push_back({kPositProductEnvVar, kProductName});

   // We need a UUID to tie the refresh token to the job, whether it's audited or not
   pJob->tags.push_back(kPwbJobUuidTag ":" + uuid);

   // to send back audit details the audited job needs to know it's job id - so
   // this is generated here, saved to the database below, and consulted late
   // wher.
   if (isAudited)
   {
      pJob->environment.push_back(std::make_pair("PWB_AUDITED_JOB_ID", uuid));
      pJob->tags.push_back(std::string(kAuditedJobTag) + ":true");
      pJob->tags.push_back(std::string(kAuditedJobIdTag) + ":" + uuid);
   }
   else
   {
      pJob->tags.push_back(std::string(kAuditedJobTag) + ":false");
   }

   rstudio::job_launcher::client::GetJobCompletionHandler onComplete =
       [=](const rstudio::job_launcher::impls::JobPtr& pJob)
   {
      if (!pJob)
      {
         onError(
             systemError(boost::system::errc::protocol_error, ERROR_LOCATION));
         return;
      }

      if (jobCompletionHandler)
      {
         jobCompletionHandler(pJob);
         return;
      }

      auto token = session::rpc_refresh::sessionRefreshTokenManager().allocateToken(username, uuid, boost::none);
      if (!token)
      {
         Error error = token.error();
         error.addProperty("description", "Failed to create session token for User: " + username + " job UUID: " + uuid);
         onAuditedJobsError(error);
         return;
      }

      auto tokenHash = session::rpc_refresh::sessionRefreshTokenManager().recordTokenForID(token.value(), rpcCookie);
      if (!tokenHash)
      {
         Error error = tokenHash.error();
         error.addProperty("description", "Failed to create session token for User: " + username + " job UUID: " + uuid);
         onAuditedJobsError(error);
         return;
      }
      auto hashId = token.value().identity + "****************************";
      LOG_DEBUG_MESSAGE("Allocated " + hashId + " for User: " + username + " Job UUID: " + uuid);

      boost::optional<AuditedJob> maybeAuditedJob = boost::none;
      if (isAudited)
      {
         std::string storageUri =
             "file://" + getDefaultJobAuditDetailsPath(uuid);
         core::Result<AuditedJob> auditedJobDatabaseResult =
             auditedJobStore().createJob(uuid, pJob->id, username, storageUri);
         if (!auditedJobDatabaseResult)
         {
            onAuditedJobsError(auditedJobDatabaseResult.error());
            return;
         }
         maybeAuditedJob.emplace(auditedJobDatabaseResult.value());
      }

      // Search for a kJobRuntimeEnvironmentTag in the job tags in order to determine the job type for metrics
      // Default to unknown job type
      std::string jobType = metrics::kJobTypeUnknown;
      std::string jobRunTimeEnvironmentString;
      if( std::find_if(pJob->tags.begin(), pJob->tags.end(), [&jobRunTimeEnvironmentString](const std::string & tag)
         {
            // Note - In C++20 we could use std::string::starts_with
            const std::string key(kJobRuntimeEnvironmentTagKey + std::string(":"));
            if (tag.size() >= key.size() && std::equal(key.begin(), key.end(), tag.begin()))
            {
               // Get the value
               jobRunTimeEnvironmentString = tag.substr(key.size());
               return true;
            }
            return false;
         }) != pJob->tags.end())
      {
         if (jobRunTimeEnvironmentString == kJobRuntimeEnvironmentTagValueR)
         {
            jobType = metrics::kJobTypeR;
         }
         else if (jobRunTimeEnvironmentString == kJobRuntimeEnvironmentTagValuePython)
         {
            jobType = metrics::kJobTypePython;
         }
      }

      metrics::workbenchJobLaunch(jobType, isAudited);

      if (jsonRpcResponse)
      {
         JobJsonBuilderInput jobJsonBuilderInput(pJob, maybeAuditedJob);
         core::Result<json::Object> maybeResult =
             jobToJsonResponse(jobJsonBuilderInput);
         if (!maybeResult)
         {
            Error error = maybeResult.error();
            error.addProperty("statusCode",
                              static_cast<int>(http::status::BadRequest));
            onAuditedJobsError(error);
            return;
         }
         json::setJsonRpcResult(maybeResult.value(), &pConnection->response());
      }
      else
      {
         JobJsonBuilderInput jobJsonBuilderInput(pJob, maybeAuditedJob);
         core::Result<json::JsonRpcResponse> maybeResult =
             jobToJsonRpcResponse(jobJsonBuilderInput);
         if (!maybeResult)
         {
            Error error = maybeResult.error();
            error.addProperty("statusCode",
                              static_cast<int>(http::status::BadRequest));
            onAuditedJobsError(error);
            return;
         }

         json::JsonRpcResponse result = maybeResult.value();
         json::setJsonRpcResponse(result, &pConnection->response());
      }

      pConnection->writeResponse();
   };

   const auto onValidationSuccess =
       [=](const rstudio::job_launcher::impls::JobPtr pJob)
   {
      Error error = job_launcher::submitJob(username, pJob, applyConfigSettings, onComplete, onError);
      if (error)
      {
         onError(error);
         return;
      }
   };

   const auto onValidationFailure = [=](const Error& error) { onError(error); };

   validateJobParams(pJob, username, onValidationSuccess, onValidationFailure);
}

void submitJobRpc(const std::string& username,
                  boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);

   json::Object job;
   Error error = json::readParams(jsonRequest.params, &job);
   if (error)
   {
      onError(error);
      return;
   }

   submitJob(username,
             pConnection,
             job,
             true /*applyConfigSettings*/,
             false /* jsonRpcResponse */,
             false /* isAudited */);
}

void submitAuditedJobRpc(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   http::ErrorHandler onError =
       boost::bind(onAuditedJobsRpcError, pConnection, _1);

   json::Object job;
   Error error = json::readParams(jsonRequest.params, &job);
   if (error)
   {
      error.addProperty("statusCode",
                        static_cast<int>(http::status::BadRequest));
      onError(error);
      return;
   }

   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::Audited_Jobs, &error))
   {
      LOG_DEBUG_MESSAGE(
          "Audited jobs is not allowed at current license level.");
      error.addProperty("statusCode",
                        static_cast<int>(http::status::Forbidden));
      onError(error);
      return;
   }

   if (!getServerBoolOption(kFeatureAuditedJobs))
   {
      LOG_DEBUG_MESSAGE("Audited jobs is not enabled.");
      error = core::Error(boost::system::errc::permission_denied,
                          "Audited jobs is not enabled.",
                          ERROR_LOCATION);
      error.addProperty("statusCode",
                        static_cast<int>(http::status::Forbidden));
      onError(error);
      return;
   }

   // this is done here instead of in convertJobToPwbSupervisor because the
   // pwb-supervisor is built in the IDE's java code.
   json::Array finalArgs;
   json::readObject(job, "args", finalArgs);

   if (getServerBoolOption(kAuditedJobsDetailsEnvironment))
   {
      finalArgs.push_back("--audit-details-environment");
   }
   if (getServerBoolOption(kAuditedJobsDetailsUserDefined))
   {
      finalArgs.push_back("--audit-details-user-defined");
   }

   job["args"] = finalArgs;

   submitJob(username,
             pConnection,
             job,
             true /*applyConfigSettings*/,
             false /* jsonRpcResponse */,
             true /* isAudited */);
}

void apiSubmitJobRpc(const std::string& username,
                     boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   json::Object request = jsonRequest.toJsonObject();

   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);
   json::Object job;
   bool applyConfigSettings = false;
   Error error = json::readObject(jsonRequest.kwparams,
                                  "job",
                                  job,
                                  "applyConfigSettings",
                                  applyConfigSettings);
   if (error)
   {
      onError(error);
      return;
   }
   submitJob(username,
             pConnection,
             job,
             applyConfigSettings,
             false /* jsonRpcResponse */);
}

void getJobs(const std::string& username,
             boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   // extract the fields from the request; no error handling is done here as
   // it's expected these might not exist (in which case we'll just return all
   // the fields)
   json::Array requestFields;
   std::vector<std::string> jobFields;
   json::readObject(jsonRequest.kwparams, "fields", requestFields);
   requestFields.toVectorString(jobFields);

   // extract the tags from the request
   json::Array requestTags;
   std::vector<std::string> jobTags;
   json::readObject(jsonRequest.kwparams, "tags", requestTags);
   requestTags.toVectorString(jobTags);

   // extract the statuses from the request
   json::Array requestStatuses;
   std::vector<std::string> jobStatuses;
   json::readObject(jsonRequest.kwparams, "statuses", requestStatuses);
   requestStatuses.toVectorString(jobStatuses);

   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);

   auto onComplete =
       [=](const std::vector<rstudio::job_launcher::impls::JobPtr>& jobs)
   {
      json::Array jobsArray;
      for (const rstudio::job_launcher::impls::JobPtr& pJob : jobs)
      {
         jobsArray.push_back(pJob->toJson());
      }

      json::JsonRpcResponse response;
      response.setField("jobs", jobsArray);
      response.setResult(true);

      LOG_DEBUG_MESSAGE(
          "Sending response with: " + std::to_string(jobs.size()) +
          " jobs for: " + pConnection->request().debugInfoFinal());

      json::setJsonRpcResponse(response, &pConnection->response());
      pConnection->writeResponse();
   };

   Error error = launcherClient()->getJobs(
       jobFields, jobStatuses, jobTags, username, onComplete, onError);
   if (error)
   {
      onError(error);
      return;
   }
}

void getAuditedJobState(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{

   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);
   http::ErrorHandler onAuditedJobsError =
       boost::bind(onAuditedJobsRpcError, pConnection, _1);

   std::string auditedJobId;
   Error error = json::readParams(jsonRequest.params, &auditedJobId);
   if (error)
   {
      error.addProperty("statusCode",
                        static_cast<int>(http::status::BadRequest));
      onAuditedJobsError(error);
      return;
   }

   LOG_DEBUG_MESSAGE("Starting getAuditedJobState for: " + auditedJobId);

   core::Result<boost::optional<AuditedJob>> maybeAuditedJob =
       auditedJobStore().getJobById(auditedJobId,
                                    username /** withOwnerUsername */);
   if (!maybeAuditedJob)
   {
      onAuditedJobsError(maybeAuditedJob.error());
      return;
   }

   if (!maybeAuditedJob.value())
   {
      error = systemError(rstudio::job_launcher::client::errc::ObjectNotFound,
                          "Audited job not found: " + auditedJobId,
                          ERROR_LOCATION);
      error.addProperty("statusCode", static_cast<int>(http::status::NotFound));
      onAuditedJobsError(error);
      return;
   }

   LOG_DEBUG_MESSAGE("Found getAuditedJobState " + auditedJobId);

   AuditedJob auditedJob = maybeAuditedJob.value().value();
   if (auditedJob.status == AuditedJobStatus::COMPLETED)
   {
      if (!auditedJob.launcherData)
      {
         onAuditedJobsError(systemError(
             boost::system::errc::protocol_error,
             "Completed audited job has no launcher data: " + auditedJobId,
             ERROR_LOCATION));
         return;
      }

      JobJsonBuilderInput jobJsonBuilderInput(auditedJob);
      core::Result<json::JsonRpcResponse> maybeResult =
          jobToJsonRpcResponse(jobJsonBuilderInput);
      if (!maybeResult)
      {
         Error error = maybeResult.error();
         error.addProperty("statusCode",
                           static_cast<int>(http::status::BadRequest));
         onAuditedJobsError(error);
         return;
      }
      json::JsonRpcResponse result = maybeResult.value();
      json::setJsonRpcResponse(result, &pConnection->response());
      pConnection->writeResponse();

      LOG_DEBUG_MESSAGE("Finished getAuditedJobState " + auditedJobId +
                        " with data from database.");

      return;
   }
   else
   {
      LOG_DEBUG_MESSAGE("Found getAuditedJobState " + auditedJobId +
                        " retrieving job state from launcher job " +
                        auditedJob.launcherJobId);
      auto onComplete = [=](const rstudio::job_launcher::impls::JobPtr& pJob)
      {
         if (!pJob)
         {
            onError(systemError(boost::system::errc::protocol_error,
                                ERROR_LOCATION));
            return;
         }

         JobJsonBuilderInput jobJsonBuilderInput(pJob, auditedJob);
         core::Result<json::JsonRpcResponse> maybeResult =
             jobToJsonRpcResponse(jobJsonBuilderInput);
         if (!maybeResult)
         {
            Error error = maybeResult.error();
            error.addProperty("statusCode",
                              static_cast<int>(http::status::BadRequest));
            onAuditedJobsError(error);
            return;
         }
         json::JsonRpcResponse result = maybeResult.value();
         json::setJsonRpcResponse(result, &pConnection->response());
         pConnection->writeResponse();

         LOG_DEBUG_MESSAGE("Finished getAuditedJobState " + auditedJobId +
                           " with data from launcher job " +
                           auditedJob.launcherJobId);
      };

      error = launcherClient()->getJobState(
          auditedJob.launcherJobId, {}, username, onComplete, onError);
      if (error)
      {
         onError(error);
         return;
      }
   }
}

void getJobState(const std::string& username,
                 boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);

   std::string jobId;
   Error error = json::readParams(jsonRequest.params, &jobId);
   if (error)
   {
      onError(error);
      return;
   }

   auto onComplete = [=](const rstudio::job_launcher::impls::JobPtr& pJob)
   {
      if (!pJob)
      {
         onError(
             systemError(boost::system::errc::protocol_error, ERROR_LOCATION));
         return;
      }

      JobJsonBuilderInput jobJsonBuilderInput(pJob);
      core::Result<json::JsonRpcResponse> maybeResult =
          jobToJsonRpcResponse(jobJsonBuilderInput);
      if (!maybeResult)
      {
         onError(maybeResult.error());
         return;
      }
      json::JsonRpcResponse result = maybeResult.value();
      json::setJsonRpcResponse(result, &pConnection->response());
      pConnection->writeResponse();
   };

   error =
       launcherClient()->getJobState(jobId, {}, username, onComplete, onError);
   if (error)
   {
      onError(error);
      return;
   }
}

void getUserDetails(const std::string& username,
                    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   json::JsonRpcResponse response;

   core::system::User userInfo;
   Error error = core::system::getUserFromUsername(username, userInfo);
   if (error)
   {
      LOG_ERROR(error);
      response.setError(error);
      pConnection->writeResponse();
      return;
   }

   json::Object user;
   user["username"] = userInfo.getUsername();
   user["run_as_user_id"] = static_cast<int>(userInfo.getUserId());
   user["run_as_group_id"] = static_cast<int>(userInfo.getGroupId());
   user["home_dir"] = userInfo.getHomePath().getAbsolutePath();

   response.setResult(user);

   json::setJsonRpcResponse(response, &pConnection->response());
   pConnection->writeResponse();
}

void controlJob(const std::string& username,
                boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);

   std::string jobId, operation;
   Error error = json::readParams(jsonRequest.params, &jobId, &operation);
   if (error)
   {
      onError(error);
      return;
   }

   auto onComplete = [=]()
   {
      json::JsonRpcResponse response;
      response.setResult(true);

      json::setJsonRpcResponse(response, &pConnection->response());
      pConnection->writeResponse();
   };

   error = launcherClient()->commandJob(
       jobId, username, operation, onComplete, onError);
   if (error)
   {
      onError(error);
      return;
   }
}

bool insertStreamListener(StreamMap& streamMap, const std::string& streamKey)
{
   LOCK_MUTEX(s_mutex)
   {
      auto iter = streamMap.find(streamKey);
      if (iter == streamMap.end())
      {
         // create a new entry for this job status listener / session with an
         // empty stream ptr whenever the connection is successful, this stream
         // handle is updated which allows us to later cancel the stream when it
         // is no longer of interest
         streamMap.insert(
             {streamKey, rstudio::job_launcher::client::StreamHandlePtr()});
         return true;
      }
      else
      {
         return false;
      }
   }
   END_LOCK_MUTEX

   // prevent compiler warning caused by macro
   return false;
}

void updateStreamListener(
    StreamMap& streamMap,
    const std::string& streamKey,
    const rstudio::job_launcher::client::StreamHandlePtr& pStreamPtr)
{
   LOCK_MUTEX(s_mutex)
   {
      auto iter = streamMap.find(streamKey);
      if (iter != streamMap.end())
      {
         iter->second = pStreamPtr;
      }
   }
   END_LOCK_MUTEX
}

void cancelStreamListener(StreamMap& streamMap, const std::string& streamKey)
{
   LOCK_MUTEX(s_mutex)
   {
      auto iter = streamMap.find(streamKey);
      if (iter == streamMap.end())
      {
         // stream doesn't exist, so no need to cancel anything
         return;
      }
      else
      {
         // remove the stream listener from the map, which also frees the stream
         // handle allowing the stream to stop
         streamMap.erase(iter);
      }
   }
   END_LOCK_MUTEX
}

// Since these responses use chunked encoding, sending an empty status here to
// close the stream.
void sendHttpStreamFinalResponse(
    boost::shared_ptr<server_core::http::ConnectionContext> pContext)
{
   // This will free up the launcher client's stream handle to close it's side
   // of the connection
   pContext->connection()->setData(boost::any());

   // Since the client now will retry the connection if it's closed (after
   // waiting a bit to keep from retrying too fast, there's no info encoded in
   // the final message.
   pContext->endStream();
}

boost::shared_ptr<server_core::http::ConnectionContext> initConnectionContext(
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    const std::string& username,
    StreamType streamType,
    HttpConnMap& httpConnMap,
    const std::string& opName)
{
   auto pContext =
       boost::make_shared<server_core::http::ConnectionContext>(pConnection);

   if (streamType == HttpStream)
   {
      boost::shared_ptr<server_core::http::ConnectionContext> pOldContext;
      int listSize = -1;
      LOCK_MUTEX(s_httpMutex)
      {
         auto mapIter = httpConnMap.find(username);
         HttpConnList pCtxList;
         if (mapIter == httpConnMap.end())
         {
            pCtxList = boost::make_shared<std::vector<
                boost::shared_ptr<server_core::http::ConnectionContext>>>();

            httpConnMap[username] = pCtxList;
         }
         else
         {
            pCtxList = mapIter->second;
         }

         if (pCtxList->size() >= s_maxStreamsPerUser)
         {
            auto listIter = pCtxList->begin();
            pOldContext = *listIter;
            pCtxList->erase(listIter);
         }
         pCtxList->push_back(pContext);

         listSize = pCtxList->size();
      }
      END_LOCK_MUTEX

      if (pOldContext)
      {
         LOG_DEBUG_MESSAGE(
             "Replacing stream connection: " +
             pOldContext->connection()->request().debugInfoFinal() + " " +
             std::to_string(listSize) +
             " streams remain for this user, with: " +
             pConnection->request().debugInfo());
         sendHttpStreamFinalResponse(pOldContext);
      }
   }

   return pContext;
}

bool removeConnectionContext(
    boost::shared_ptr<server_core::http::ConnectionContext> pContext,
    const std::string& username,
    StreamType streamType,
    HttpConnMap& httpConnMap,
    const std::string& opName)
{
   if (streamType == HttpStream)
   {
      bool foundInList = false;
      int newMapSize = -1;
      int newListSize = -1;

      LOCK_MUTEX(s_httpMutex)
      {
         auto mapIter = httpConnMap.find(username);
         if (mapIter != httpConnMap.end())
         {
            HttpConnList pCtxList = mapIter->second;
            auto ctxIt =
                std::find(pCtxList->begin(), pCtxList->end(), pContext);
            if (ctxIt != pCtxList->end())
            {
               pCtxList->erase(ctxIt);
               newListSize = pCtxList->size();
               if (newListSize == 0)
               {
                  httpConnMap.erase(mapIter);
               }
               foundInList = true;
            }
         }
         newMapSize = httpConnMap.size();
      }
      END_LOCK_MUTEX

      if (!foundInList)
      {
         LOG_DEBUG_MESSAGE(
             "Streaming context not found on remove: " + opName +
             " request: " + pContext->connection()->request().debugInfoFinal());
      }
      else
         LOG_DEBUG_MESSAGE("Removed connection context for: " +
                           pContext->connection()->request().debugInfoFinal() +
                           " with: " + std::to_string(newMapSize) +
                           " remaining" +
                           " and: " + std::to_string(newListSize) +
                           " remaining for this user");
      return foundInList;
   }
   else
      return true;
}

void sendStreamOperationSuccess(
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcResponse response;
   response.setResult(true);

   json::setJsonRpcResponse(response, &pConnection->response());
   pConnection->writeResponse();
}

void startMultiJobStatusStream(
    boost::shared_ptr<server_core::http::ConnectionContext> pContext,
    const std::string& sessionId,
    const std::string& username,
    StreamType streamType)
{
   boost::shared_ptr<std::atomic_bool> pSentSuccess =
       boost::make_shared<std::atomic_bool>(false);

   auto startStream = [=](ExponentialBackoffPtr pBackoff)
   {
      LOG_DEBUG_MESSAGE("Starting multi job status stream: " + sessionId + ":" +
                        username + ":" +
                        (streamType == HttpStream ? "http" : "dist"));

      auto onError = [=](const Error& error)
      {
         LOG_ERROR_MESSAGE("Error occurred while streaming job status");

         if (pSentSuccess->load())
         {
            LOG_ERROR(error);

            // retry the stream
            pBackoff->next();
         }
         else
         {
            // Make sure no one already responded to this connection
            if (removeConnectionContext(pContext,
                                        username,
                                        streamType,
                                        s_jobStatusHttpConns,
                                        "job status"))
               onLauncherRpcError(pContext->connection(), error);
         }
      };

      auto onJobStatus = [=](const json::Object& jobStatus) -> bool
      {
         if (!pSentSuccess->load() && streamType == DistEvtStream)
         {
            sendStreamOperationSuccess(pContext->connection());
            *pSentSuccess = true;
         }

         if (jobStatus.isEmpty())
         {
            LOG_DEBUG_MESSAGE("Job status stream for username: " + username +
                              " received empty response - restarting");
            // status stream ended unexpectedly - restart it
            pBackoff->next();
            return false;
         }

         // fetch the details of the update from the json object
         std::string jobId, status;
         Error error =
             json::readObject(jobStatus, "id", jobId, "status", status);
         if (error)
         {
            onError(error);
            return false;
         }

         // read optional status message from the object
         std::string statusMessage;
         error = json::getOptionalParam(
             jobStatus, "statusMessage", std::string(), &statusMessage);

         // construct update payload
         json::Object payload;
         payload["jobId"] = jobId;
         payload["status"] = status;
         if (!statusMessage.empty())
            payload["statusMessage"] = statusMessage;

         if (streamType == DistEvtStream)
         {
            // emit a distributed event containing the job status update details
            core::DistributedEvent event(core::DistEvtLauncherJobStatusChanged,
                                         payload);
            emitDistributedEvent(kDistEvtTargetSession, sessionId, event);
         }
         else if (streamType == HttpStream)
         {
            LOG_DEBUG_MESSAGE("Sending job status update for username: " +
                              username + ": " + payload.writeFormatted());

            // write the job update to the chunk stream
            pContext->writeStreamResponse(payload, http::status::Ok);

            // If the write detects the stream is closed, it's ok to stop
            // tracking it
            if (pContext->isClosed())
               removeConnectionContext(pContext,
                                       username,
                                       streamType,
                                       s_jobStatusHttpConns,
                                       "job status");
         }

         return !pContext->isClosed();
      };

      // start the stream
      rstudio::job_launcher::client::StreamHandlePtr pStreamHandle;
      Error error = launcherClient()->getJobsStatus(
          username, onJobStatus, onError, &pStreamHandle);
      if (error)
      {
         onError(error);
      }

      if (streamType == DistEvtStream)
      {
         updateStreamListener(
             s_jobStatusListeners, sessionId + ".*", pStreamHandle);
      }
      else if (streamType == HttpStream)
      {
         pContext->connection()->setData(pStreamHandle);
      }
   };

   if (streamType == DistEvtStream)
   {
      // register this listener
      bool inserted =
          insertStreamListener(s_jobStatusListeners, sessionId + ".*");
      // This logic for doing nothing if a stream exists should be removed in
      // the future. It was removed in startJobOutputStream to address Issue
      // #3972. Instead, if the stream listener already exists, we should assume
      // it is stale and restart the stream
      if (!inserted && streamType)
      {
         // stream already exists - no need to do anything
         sendStreamOperationSuccess(pContext->connection());
         return;
      }
   }
   else if (streamType == HttpStream)
   {
      // for http streaming, just terminate when the connection does
      pContext->setConnectionClosedCallback(
          [=]()
          {
             if (removeConnectionContext(pContext,
                                         username,
                                         streamType,
                                         s_jobStatusHttpConns,
                                         "job status"))
                LOG_DEBUG_MESSAGE(
                    "Client closed jobs stream for: " +
                    pContext->connection()->request().debugInfoFinal());
             else
                LOG_DEBUG_MESSAGE(
                    "Connection timed out for job stream: " +
                    pContext->connection()->request().debugInfoFinal());
             // dispose of the launcher stream to clean up the connection
             pContext->connection()->setData(boost::any());
          });
   }

   // create an exponential backoff timer for restarting the streaming operation
   ExponentialBackoffPtr pBackoff = boost::make_shared<ExponentialBackoff>(
       pContext->connection()->ioContext(),
       boost::posix_time::milliseconds(100),
       boost::posix_time::milliseconds(10000),
       startStream);

   pBackoff->next();
}

void startSingleJobStatusStream(
    boost::shared_ptr<server_core::http::ConnectionContext> pContext,
    const std::string& sessionId,
    const std::string& jobId,
    const std::string& username,
    StreamType streamType)
{
   boost::shared_ptr<std::atomic_bool> pSentSuccess =
       boost::make_shared<std::atomic_bool>(false);

   auto startStream = [=](ExponentialBackoffPtr pBackoff)
   {
      LOG_DEBUG_MESSAGE("Starting job status stream: " + sessionId + ":" +
                        jobId + ":" + username + ":" +
                        (streamType == HttpStream ? "http" : "dist"));

      auto onError = [=](const Error& error)
      {
         if (pSentSuccess->load())
         {
            Error newError = error;
            newError.addProperty(
                "description", "failed to start job status stream - retrying");
            LOG_ERROR(newError);

            // retry the stream
            pBackoff->next();
         }
         else
         {
            // Make sure no one already responded to this connection
            if (removeConnectionContext(pContext,
                                        username,
                                        streamType,
                                        s_jobStatusHttpConns,
                                        "job status single"))
               onLauncherRpcError(pContext->connection(), error);
         }
      };

      auto onJobStatus =
          [=](const std::string& jobStatus, const std::string& statusMessage)
      {
         if (!pSentSuccess->load() && streamType == DistEvtStream)
         {
            sendStreamOperationSuccess(pContext->connection());
            *pSentSuccess = true;
         }

         if (jobStatus.empty())
         {
            // status stream ended unexpectedly - restart it
            pBackoff->next();
            return false;
         }

         // create update payload
         core::json::Object payload;
         payload["id"] = jobId;
         payload["status"] = jobStatus;
         if (!statusMessage.empty())
            payload["statusMessage"] = statusMessage;

         if (streamType == DistEvtStream)
         {
            // emit a distributed event containing the job status update details
            core::DistributedEvent event(core::DistEvtLauncherJobStatusChanged,
                                         payload);
            emitDistributedEvent(kDistEvtTargetSession, sessionId, event);
         }
         else if (streamType == HttpStream)
         {
            // write the job status update to the chunk stream
            pContext->writeStreamResponse(payload, http::status::Ok);

            // If the write detects the stream is closed, it's ok to stop
            // tracking it
            if (pContext->isClosed())
               removeConnectionContext(pContext,
                                       username,
                                       streamType,
                                       s_jobStatusHttpConns,
                                       "job status single");
         }

         return !pContext->isClosed();
      };

      // start the stream
      rstudio::job_launcher::client::StreamHandlePtr pStreamHandle;
      Error error = launcherClient()->getJobStatus(
          jobId, username, onJobStatus, onError, &pStreamHandle);
      if (error)
         onError(error);

      if (streamType == DistEvtStream)
      {
         updateStreamListener(
             s_jobStatusListeners, sessionId + "." + jobId, pStreamHandle);
      }
      else if (streamType == HttpStream)
      {
         pContext->connection()->setData(pStreamHandle);
      }
   };

   if (streamType == DistEvtStream)
   {
      // register this listener
      bool inserted =
          insertStreamListener(s_jobStatusListeners, sessionId + "." + jobId);
      // This logic for doing nothing if a stream exists should be removed in
      // the future. It was removed in startJobOutputStream to address Issue
      // #3972. Instead, if the stream listener already exists, we should assume
      // it is stale and restart the stream
      if (!inserted)
      {
         // stream already exists - no need to do anything
         sendStreamOperationSuccess(pContext->connection());
         return;
      }
   }
   else if (streamType == HttpStream)
   {
      // for http streaming, just terminate when the connection does
      pContext->setConnectionClosedCallback(
          [=]()
          {
             if (removeConnectionContext(pContext,
                                         username,
                                         streamType,
                                         s_jobStatusHttpConns,
                                         "job status single"))
                LOG_DEBUG_MESSAGE(
                    "Client side closed single job stream: " +
                    pContext->connection()->request().debugInfoFinal());
             else
                LOG_DEBUG_MESSAGE(
                    "Connection timed out for single job stream: " +
                    pContext->connection()->request().debugInfoFinal());
             // dispose of the launcher stream to clean up the connection
             pContext->connection()->setData(boost::any());
          });
   }

   // create an exponential backoff timer for restarting the streaming operation
   ExponentialBackoffPtr pBackoff = boost::make_shared<ExponentialBackoff>(
       pContext->connection()->ioContext(),
       boost::posix_time::milliseconds(100),
       boost::posix_time::milliseconds(10000),
       startStream);

   pBackoff->next();
}

void startAuditedJobStatusStream(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    StreamType streamType)
{
   auto onError = boost::bind(onAuditedJobsRpcError, pConnection, _1);

   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   std::string sessionId, auditedJobId;
   Error error =
       json::readParams(jsonRequest.params, &sessionId, &auditedJobId);
   if (error)
   {
      error.addProperty("statusCode",
                        static_cast<int>(http::status::BadRequest));
      onError(error);
      return;
   }

   core::Result<boost::optional<AuditedJob>> maybeAuditedJob =
       auditedJobStore().getJobById(auditedJobId,
                                    username /** withOwnerUsername */);
   if (!maybeAuditedJob)
   {
      onError(maybeAuditedJob.error());
      return;
   }

   if (!maybeAuditedJob.value())
   {
      error = systemError(rstudio::job_launcher::client::errc::ObjectNotFound,
                          "Audited job not found: " + auditedJobId,
                          ERROR_LOCATION);
      error.addProperty("statusCode", static_cast<int>(http::status::NotFound));
      onError(error);
      return;
   }

   AuditedJob auditedJob = maybeAuditedJob.value().value();
   if (auditedJob.status == AuditedJobStatus::COMPLETED)
   {
      if (!auditedJob.launcherData)
      {
         error = systemError(boost::system::errc::protocol_error,
                             "Completed audited job has no launcher data: " +
                                 auditedJobId,
                             ERROR_LOCATION);
         onError(error);
         return;
      }

      // create a finished payload for the tiniest stream ever
      core::json::Object payload;
      payload["id"] = auditedJobId;
      payload["status"] = "Finished";

      auto pContext =
          boost::make_shared<server_core::http::ConnectionContext>(pConnection);
      pContext->writeStreamResponse(payload, http::status::Ok);
      sendHttpStreamFinalResponse(pContext);
      return;
   }
   else
   {
      // start a new connection context
      auto pContext = initConnectionContext(pConnection,
                                            username,
                                            streamType,
                                            s_jobStatusHttpConns,
                                            "job status");
      startSingleJobStatusStream(
          pContext, sessionId, auditedJob.launcherJobId, username, streamType);
   }
}

void startJobStatusStream(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    StreamType streamType)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   std::string sessionId, jobId;
   Error error = json::readParams(jsonRequest.params, &sessionId, &jobId);
   if (error)
   {
      onLauncherRpcError(pConnection, error);
      return;
   }

   // start a new connection context
   auto pContext = initConnectionContext(
       pConnection, username, streamType, s_jobStatusHttpConns, "job status");

   if (!jobId.empty() && jobId != "*")
   {
      startSingleJobStatusStream(
          pContext, sessionId, jobId, username, streamType);
   }
   else
   {
      startMultiJobStatusStream(pContext, sessionId, username, streamType);
   }
}

void stopStream(StreamMap& streamMap,
                const std::string& username,
                boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   std::string sessionId, jobId;
   Error error = json::readParams(jsonRequest.params, &sessionId, &jobId);
   if (error)
   {
      onLauncherRpcError(pConnection, error);
      return;
   }

   if (jobId.empty())
      jobId = "*";

   cancelStreamListener(streamMap, sessionId + "." + jobId);

   sendStreamOperationSuccess(pConnection);
}

void stopStatusStream(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   stopStream(s_jobStatusListeners, username, pConnection);
}

void stopOutputStream(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   stopStream(s_jobOutputListeners, username, pConnection);
}

void stopResourceUtilizationStream(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   stopStream(s_jobResourceUtilizationListeners, username, pConnection);
}

// Split this function out of the end of startJobOutputStream - declaring here
// to keep the diffs sane
void doStartJobOutputStream(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    StreamType streamType,
    const std::string& sessionId,
    const std::string& jobId);

void startJobOutputStream(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    StreamType streamType)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   std::string sessionId, jobId;
   Error error = json::readParams(jsonRequest.params, &sessionId, &jobId);
   if (error)
   {
      onLauncherRpcError(pConnection, error);
      return;
   }

   doStartJobOutputStream(username, pConnection, streamType, sessionId, jobId);
}

void doAuditedJobOutputStream(
    const std::string& auditedJobId,
    const std::string& username,
    const std::string& sessionId,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   LOG_DEBUG_MESSAGE("Starting getAuditedJobOutput for: " + auditedJobId);
   auto onError = boost::bind(onAuditedJobsRpcError, pConnection, _1);

   core::Result<boost::optional<AuditedJob>> result =
       auditedJobStore().getJobById(auditedJobId);
   if (!result)
   {
      onError(result.error());
      return;
   }

   boost::optional<AuditedJob> maybeAuditedJob = result.value();
   if (!maybeAuditedJob)
   {
      core::Error error = core::Error(boost::system::errc::invalid_argument,
                                      "Audited job not found: " + auditedJobId,
                                      ERROR_LOCATION);
      error.addProperty("statusCode", static_cast<int>(http::status::NotFound));
      onError(error);
      return;
   }

   AuditedJob auditedJob = maybeAuditedJob.value();
   if (auditedJob.status == AuditedJobStatus::COMPLETED)
   {
      LOG_DEBUG_MESSAGE("Found getAuditedJobOutput " + auditedJobId);

      // If the job is completed, we get the job output from the
      // AuditDetailsStore
      std::string rootJobPath = getDefaultJobAuditDetailsPath(auditedJob.id);
      auto result = getAuditDetails(rootJobPath);
      if (!result)
      {
         onError(result.error());
         return;
      }

      AuditDetails auditDetails = result.value();
      std::vector<json::Object> outputObjs;
      if (auditDetails.jobOutput.empty())
      {
         json::Object obj;
         obj["outputType"] = "stdout";
         obj["output"] = "";
         obj["jobId"] = auditedJobId;
         obj["outputSource"] = "audit_details_store";
         outputObjs.push_back(obj);
      }
      else
      {
         std::vector<std::string> chunks;
         std::istringstream stream(auditDetails.jobOutput);
         std::string line;

         // Split the string by newline
         while (std::getline(stream, line))
         {
            if (!line.empty())
            { // Ignore empty lines
               chunks.push_back(line);
            }
         }

         for (const std::string& chunk : chunks)
         {
            json::Value resultVal;
            Error error = resultVal.parse(chunk);
            if (error)
            {
               onError(error);
               return;
            }
            if (!resultVal.isObject())
            {
               error = core::Error(boost::system::errc::invalid_argument,
                                   "Expected object for audited job output",
                                   ERROR_LOCATION);

               onError(error);
               return;
            }
            json::Object outputObj = resultVal.getObject();
            if (!outputObj.hasMember("output"))
            {
               outputObj["output"] = "";
               outputObj["outputType"] = "stdout";
               outputObj["outputSource"] = "audit_details_store";
            }
            outputObjs.push_back(outputObj);
         }
      }

      auto pContext =
          boost::make_shared<server_core::http::ConnectionContext>(pConnection);

      for (json::Object& outputObj : outputObjs)
      {
         pContext->writeStreamResponse(outputObj, http::status::Ok);
      }

      sendHttpStreamFinalResponse(pContext);

      LOG_DEBUG_MESSAGE("Sent entire getAuditedJobOutput response " +
                        auditedJobId +
                        "for: " + pConnection->request().debugInfo());
   }
   else
   {
      std::string launcherJobId = auditedJob.launcherJobId;
      // If the job is not completed, we get the output from Job Launcher
      LOG_DEBUG_MESSAGE("Sending getAuditedJobOutput request to job launcher " +
                        auditedJobId +
                        " for: " + pConnection->request().debugInfo());
      job_launcher::rpc::startJobOutputStreamFromApi(
          username, pConnection, launcherJobId);
   }
}

void startAuditedJobOutputStream(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   std::string sessionId, auditedJobId;
   Error error =
       json::readParams(jsonRequest.params, &sessionId, &auditedJobId);
   if (error)
   {
      error.addProperty("statusCode",
                        static_cast<int>(http::status::BadRequest));
      onAuditedJobsRpcError(pConnection, error);
      return;
   }

   doAuditedJobOutputStream(auditedJobId, username, sessionId, pConnection);
}

void doStartJobOutputStream(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    StreamType streamType,
    const std::string& sessionId,
    const std::string& jobId)
{
   boost::shared_ptr<std::atomic_bool> pSentSuccess =
       boost::make_shared<std::atomic_bool>(false);

   // start a new connection context
   auto pContext = initConnectionContext(
       pConnection, username, streamType, s_jobOutputHttpConns, "job output");

   auto startStream = [=](ExponentialBackoffPtr pBackoff)
   {
      LOG_DEBUG_MESSAGE("Starting output stream for: " +
                        pContext->connection()->request().debugInfo());

      auto onError = [=](const Error& error)
      {
         if (pSentSuccess->load())
         {
            Error newError = error;
            newError.addProperty("op", "Interrupted output_stream - retrying");

            LOG_ERROR(newError);

            // retry the stream
            pBackoff->next();
         }
         else
         {
            onLauncherRpcError(pConnection, error);
         }
      };

      auto onJobOutput = [=](const json::Object& jobOutput)
      {
         if (!pSentSuccess->load() && streamType == DistEvtStream)
         {
            sendStreamOperationSuccess(pConnection);
            *pSentSuccess = true;
         }

         std::string outputType, output;
         bool cancel = false;

         if (!jobOutput.isEmpty())
         {
            Error error = json::readObject(
                jobOutput, "outputType", outputType, "output", output);
            if (error)
            {
               LOG_ERROR_MESSAGE("Could not parse job output stream object: " +
                                 jobOutput.write());
               LOG_ERROR(error);
               cancel = true;
            }
            LOG_DEBUG_MESSAGE("job output: " + jobOutput.writeFormatted());
         }
         else
         {
            LOG_DEBUG_MESSAGE("empty job output - cancelling");
            cancel = true;
         }

         // create and emit a distributed event containing the job status update
         // details
         core::json::Object payload;
         // It's confusing to have jobId in each payload when it was passed in
         // as an arg and I bet it's only used in the distributed event case but
         // not making that change here
         payload["jobId"] = jobId;
         payload["outputType"] = outputType;
         payload["output"] = output;
         payload["outputSource"] = "job_launcher";

         if (streamType == DistEvtStream)
         {
            core::DistributedEvent event(core::DistEvtLauncherJobOutput,
                                         payload);
            emitDistributedEvent(kDistEvtTargetSession, sessionId, event);
         }
         else if (streamType == HttpStream)
         {
            pContext->writeStreamResponse(payload, http::status::Ok);

            if (pContext->isClosed() || cancel)
            {
               removeConnectionContext(pContext,
                                       username,
                                       streamType,
                                       s_jobOutputHttpConns,
                                       "job output");
               // close the client's connection
               if (cancel)
                  pContext->endStream();
            }
         }

         return !cancel && !pContext->isClosed();
      };

      // start the stream
      rstudio::job_launcher::client::StreamHandlePtr pStreamHandle;
      Error error = launcherClient()->getJobOutput(
          jobId, username, onJobOutput, onError, &pStreamHandle);
      if (error)
         onError(error);

      if (streamType == DistEvtStream)
      {
         updateStreamListener(
             s_jobOutputListeners, sessionId + "." + jobId, pStreamHandle);
      }
      else if (streamType == HttpStream)
      {
         pContext->connection()->setData(pStreamHandle);
      }
   };

   if (streamType == DistEvtStream)
   {
      // register this listener
      insertStreamListener(s_jobOutputListeners, sessionId + "." + jobId);
   }
   else if (streamType == HttpStream)
   {
      // for http streaming, just terminate when the connection does
      pContext->setConnectionClosedCallback(
          [=]()
          {
             if (removeConnectionContext(pContext,
                                         username,
                                         streamType,
                                         s_jobOutputHttpConns,
                                         "job output"))
                LOG_DEBUG_MESSAGE(
                    "Client closed job output stream for: " +
                    pContext->connection()->request().debugInfoFinal());
             else
                LOG_DEBUG_MESSAGE(
                    "Connection timed out for job output stream: " +
                    pContext->connection()->request().debugInfoFinal());
             // dispose of the launcher stream to clean up the connection
             pContext->connection()->setData(boost::any());
          });
   }

   // create an exponential backoff timer for restarting the streaming operation
   ExponentialBackoffPtr pBackoff = boost::make_shared<ExponentialBackoff>(
       pConnection->ioContext(),
       boost::posix_time::milliseconds(100),
       boost::posix_time::milliseconds(10000),
       startStream);

   pBackoff->next();
}

void doStartJobResourceUtilizationStream(
    const std::string& jobId,
    const std::string& sessionId,
    const std::string& username,
    const boost::shared_ptr<core::http::AsyncConnection> pConnection,
    const StreamType streamType)
{
   boost::shared_ptr<std::atomic_bool> pSentSuccess =
       boost::make_shared<std::atomic_bool>(false);

   // start a new connection context
   auto pContext = initConnectionContext(pConnection,
                                         username,
                                         streamType,
                                         s_jobResourceUtilizationHttpConns,
                                         "job resource util");

   auto startStream = [=](ExponentialBackoffPtr pBackoff)
   {
      auto onError = [=](const Error& error)
      {
         if (pSentSuccess->load())
         {
            LOG_ERROR(error);

            // retry the stream
            pBackoff->next();
         }
         else
         {
            onLauncherRpcError(pConnection, error);
         }
      };

      auto onResourceOutput = [=](const json::Object& resourceUtil)
      {
         if (!pSentSuccess->load() && streamType == DistEvtStream)
         {
            sendStreamOperationSuccess(pConnection);
            *pSentSuccess = true;
         }

         std::string outputType, output;
         bool cancel = false;

         if (resourceUtil.isEmpty())
         {
            cancel = true;
         }

         // create and emit a distributed event containing the job status update
         // details
         json::Object payload = resourceUtil;
         payload["jobId"] = jobId;

         if (streamType == DistEvtStream)
         {
            core::DistributedEvent event(
                core::DistEvtLauncherJobResourceUtilization, payload);
            emitDistributedEvent(kDistEvtTargetSession, sessionId, event);
         }
         else
         {
            pContext->writeStreamResponse(payload, http::status::Ok);

            if (pContext->isClosed())
               removeConnectionContext(pContext,
                                       username,
                                       streamType,
                                       s_jobResourceUtilizationHttpConns,
                                       "job resource util");
         }

         return !cancel && !pContext->isClosed();
      };

      // start the stream
      rstudio::job_launcher::client::StreamHandlePtr pStreamHandle;
      Error error = launcherClient()->getJobResourceUtilization(
          jobId, username, onResourceOutput, onError, &pStreamHandle);
      if (error)
         onError(error);

      if (streamType == DistEvtStream)
      {
         updateStreamListener(s_jobResourceUtilizationListeners,
                              sessionId + "." + jobId,
                              pStreamHandle);
      }
      else if (streamType == HttpStream)
      {
         pContext->connection()->setData(pStreamHandle);
      }
   };

   if (streamType == DistEvtStream)
   {
      // register this listener
      bool inserted = insertStreamListener(s_jobResourceUtilizationListeners,
                                           sessionId + "." + jobId);
      // This logic for doing nothing if a stream exists should be removed in
      // the future. It was removed in startJobOutputStream to address Issue
      // #3972. Instead, if the stream listener already exists, we should assume
      // it is stale and restart the stream
      if (!inserted)
      {
         // stream already exists - no need to do anything
         sendStreamOperationSuccess(pConnection);
         return;
      }
   }
   else if (streamType == HttpStream)
   {
      // for http streaming, just terminate when the connection does
      pContext->setConnectionClosedCallback(
          [=]()
          {
             if (removeConnectionContext(pContext,
                                         username,
                                         streamType,
                                         s_jobResourceUtilizationHttpConns,
                                         "job resource util"))
                LOG_DEBUG_MESSAGE(
                    "Client closed resource util stream for: " +
                    pContext->connection()->request().debugInfoFinal());
             else
                LOG_DEBUG_MESSAGE(
                    "Connection timed out for resource util stream: " +
                    pContext->connection()->request().debugInfoFinal());
             // dispose of the launcher stream to clean up the connection
             pContext->connection()->setData(boost::any());
          });
   }

   // create an exponential backoff timer for restarting the streaming operation
   ExponentialBackoffPtr pBackoff = boost::make_shared<ExponentialBackoff>(
       pConnection->ioContext(),
       boost::posix_time::milliseconds(100),
       boost::posix_time::milliseconds(10000),
       startStream);

   pBackoff->next();
}

void startAuditedJobResourceUtilizationStream(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   auto onError = boost::bind(onAuditedJobsRpcError, pConnection, _1);

   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   std::string sessionId, auditedJobId;
   Error error =
       json::readParams(jsonRequest.params, &sessionId, &auditedJobId);
   if (error)
   {
      error.addProperty("statusCode",
                        static_cast<int>(http::status::BadRequest));
      onError(error);
      return;
   }

   core::Result<boost::optional<AuditedJob>> maybeAuditedJob =
       auditedJobStore().getJobById(auditedJobId,
                                    username /** withOwnerUsername */);
   if (!maybeAuditedJob)
   {
      onError(maybeAuditedJob.error());
      return;
   }

   if (!maybeAuditedJob.value())
   {
      error = systemError(rstudio::job_launcher::client::errc::ObjectNotFound,
                          "Audited job not found: " + auditedJobId,
                          ERROR_LOCATION);
      error.addProperty("statusCode", static_cast<int>(http::status::NotFound));
      onError(error);
      return;
   }

   AuditedJob auditedJob = maybeAuditedJob.value().value();
   if (auditedJob.status == AuditedJobStatus::COMPLETED)
   {
      error = systemError(
          boost::system::errc::operation_not_permitted,
          "Cannot get resource utilization for completed audited job: " +
              auditedJobId,
          ERROR_LOCATION);
      error.addProperty("statusCode", static_cast<int>(http::status::Conflict));
      onError(error);
      return;
   }
   else
   {
      // start a new connection context
      doStartJobResourceUtilizationStream(auditedJob.launcherJobId,
                                          sessionId,
                                          username,
                                          pConnection,
                                          StreamType::HttpStream);
   }
}

void startJobResourceUtilizationStream(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    StreamType streamType)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   std::string sessionId, jobId;
   Error error = json::readParams(jsonRequest.params, &sessionId, &jobId);
   if (error)
   {
      onLauncherRpcError(pConnection, error);
      return;
   }
   doStartJobResourceUtilizationStream(
       jobId, sessionId, username, pConnection, streamType);
}

void getSessionResourceUtilization(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   std::string sessionId, requestUsername;
   Error error =
       json::readParams(jsonRequest.params, &sessionId, &requestUsername);
   if (error)
   {
      onLauncherRpcError(pConnection, error);
      return;
   }

   if (!validateLauncherRpcAuth(pConnection, username, requestUsername))
      return;

   auto onResourceOutput = [=](const json::Object& resourceUtil)
   {
      LOG_DEBUG_MESSAGE("Sending session resource response: " +
                        resourceUtil.writeFormatted());

      pConnection->response().setBody(resourceUtil.write());
      pConnection->writeResponse();

      // stop stream - we only want the latest snapshot
      return false;
   };

   auto onError = boost::bind(onLauncherRpcError, pConnection, _1);

   error = launcherClient()->getSessionJob(
       sessionId,
       requestUsername,
       false,
       false,
       [=](const rstudio::job_launcher::impls::JobPtr& pJob)
       {
          LOG_DEBUG_MESSAGE("Getting job resource response for: " + sessionId);

          // start the stream
          Error error = launcherClient()->getJobResourceUtilization(
              pJob->id, requestUsername, onResourceOutput, onError);
          if (error)
             onError(error);
       },
       onError);
}

void proxyMonitorRequest(
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // create connection to local monitor socket
   boost::shared_ptr<core::http::LocalStreamAsyncClient> pClient(
       new core::http::LocalStreamAsyncClient(
           pConnection->ioContext(), monitorSocketPath(), true));

   auto onSuccess = [=](const http::Response& response)
   {
      pConnection->response().assign(response);
      pConnection->writeResponse();
   };

   auto onFailure = [=](const Error& error)
   {
      LOG_ERROR(error);
      pConnection->response().setStatusCode(http::status::InternalServerError);
      pConnection->writeResponse();
   };

   pClient->request().assign(pConnection->request());

   // rewrite the URI to send to the monitor to not include the /monitor URI
   // prefix
   std::string newUri =
       boost::replace_first_copy(pConnection->request().uri(), "/monitor", "");
   pClient->request().setUri(newUri);

   // stamp the monitor shared secret on the request so it is authorized
   pClient->request().setHeader(kMonitorSharedSecretHeader,
                                server::options().monitorSharedSecret());

   // proxy the request
   pClient->execute(onSuccess, onFailure);
}

void getSessionPassword(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcResponse response;
   if (passwordManager().isActive())
   {
      response.setResult(true);
      json::JsonRpcRequest jsonRequest;
      if (!validateRpcRequest(pConnection, &jsonRequest))
         return;

      std::string sessionId;
      Error error = json::readParams(jsonRequest.params, &sessionId);
      if (error)
      {
         onLauncherRpcError(pConnection, error);
         return;
      }
      LOG_DEBUG_MESSAGE("Retrieving password for " + username + sessionId);

      std::string passwordId = username + sessionId;
      const char* pw = passwordManager().get(passwordId);
      if (pw != NULL)
      {
         std::string password = pw;

         // load balancing - make use password unavailable in all nodes
         // each individual session has one key, so the username is not
         // sufficient to find the key. Also the username by itself is
         // reserved for the actual user password
         pam_auth::overlay::onUserPasswordUnavailable(passwordId, true);
         response.setField("password", password);
      }
      else
      {
         LOG_WARNING_MESSAGE("Password not found for " + username +
                             " session " + sessionId);
         response.setResult(false);
      }
   }
   else
   {
      response.setResult(false);
   }
   json::setJsonRpcResponse(response, &pConnection->response());
   pConnection->writeResponse();
}

int doDeleteStaleStreams(HttpConnMap& httpConnMap,
                         const std::string& opName,
                         int& numCulled)
{
   std::vector<boost::shared_ptr<server_core::http::ConnectionContext>>
       toRemoveList;

   int timeoutSecs =
       getServerIntOption(kStreamingConnectionTimeoutSeconds, 300);

   int size = 0;
   int total = 0;
   LOCK_MUTEX(s_httpMutex)
   {
      size = httpConnMap.size();
      if (size == 0)
      {
         return 0;
      }

      boost::posix_time::ptime now =
          boost::posix_time::second_clock::universal_time();

      for (auto mapIter = httpConnMap.begin(); mapIter != httpConnMap.end();)
      {
         bool mapEntRemoved = false;
         // const std::string& username = mapIter->first;
         HttpConnList pCtxList = mapIter->second;
         for (auto listIter = pCtxList->begin(); listIter != pCtxList->end();)
         {
            boost::shared_ptr<server_core::http::ConnectionContext>
                connectionContext = *listIter;
            boost::posix_time::time_duration streamDuration =
                now - connectionContext->connection()->request().startTime();
            if (streamDuration.total_seconds() > timeoutSecs)
            {
               toRemoveList.push_back(connectionContext);
               pCtxList->erase(listIter);
               numCulled++;

               if (pCtxList->size() == 0)
               {
                  mapIter = httpConnMap.erase(mapIter);
                  mapEntRemoved = true;
               }
            }
            else
            {
               ++listIter;
               total++;
            }
         }
         if (!mapEntRemoved)
            ++mapIter;
      }
   }
   END_LOCK_MUTEX

   for (boost::shared_ptr<server_core::http::ConnectionContext> pToRemove :
        toRemoveList)
   {
      LOG_DEBUG_MESSAGE("Closing idle: " + opName + " stream connection: " +
                        pToRemove->connection()->request().debugInfoFinal());

      sendHttpStreamFinalResponse(pToRemove);
   }
   return total;
}

} // anonymous namespace

void markSessionAsShuttingDown(const std::string& sessionId, const std::string& username)
{
   size_t numRowsUpdated = 0;
   // Move the session from one of the states: launching, pending, starting, running to "shutting down"
   std::vector<std::string> prevStates = { core::r_util::kActivityStateLaunching, core::r_util::kActivityStatePending,
                                           core::r_util::kActivityStateStarting, core::r_util::kActivityStateRunning };

   Error error = storage::setSessionActivityState(sessionId, username, core::r_util::kActivityStateShuttingDown,
                                                  prevStates, &numRowsUpdated);
   if (error)
      LOG_ERROR(error);

   if (numRowsUpdated == 0)
   {
      LOG_DEBUG_MESSAGE("Not updating session state to shutting down for session: " + sessionId + ":" + username +
                        " it is in state:" + storage::getSessionActivityState(sessionId, username));
   }
}

void submitJobFromApi(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    const json::Object& job,
    bool applyConfigSettings,
    bool isAudited)
{
   submitJob(username, pConnection, job, applyConfigSettings, true, isAudited);
}

void submitInspectionJob(
      const std::string& username,
      boost::shared_ptr<core::http::AsyncConnection> pConnection,
      const json::Object& job,
      const std::string clusterName,
      const boost::optional<std::string>& resourceId)
{
   std::string jobOutput;
   boost::mutex completionMutex;
   boost::condition_variable completionCV;
   bool operationCompleted = false;
   int timout = getServerIntOption(kInspectionTimeout, 300); // default to 5 minutes
   auto timedOut = boost::make_shared<std::atomic<bool>>(false);

   rstudio::job_launcher::client::GetJobCompletionHandler jobCompletionHandler =
      [timedOut, &completionMutex, &completionCV, &operationCompleted, &jobOutput, username, pConnection]
      (const rstudio::job_launcher::impls::JobPtr& pJob)
   {
      // start retrieving the job output
      auto onJobOutput = [timedOut, &completionMutex, &completionCV, &operationCompleted, &jobOutput]
      (const json::Object& jobOutputChunk)
      {
         // check for timeout - otherwise continue
         if (timedOut->load()) {
            return false;
         }

         LOG_DEBUG_MESSAGE("Inspection job output: " + jobOutputChunk.writeFormatted());
         if (jobOutputChunk.isEmpty())
         {        
            boost::lock_guard<boost::mutex> lock(completionMutex);
            operationCompleted = true;
            completionCV.notify_one();
            return false;
         }

         // Parse the output and outputType from the JSON object
         std::string output;
         std::string outputType;
         Error parseError = json::readObject(jobOutputChunk, 
                                             "output", output,
                                             "outputType", outputType);

         if (parseError) {
            LOG_ERROR_MESSAGE("Could not parse inspection job output: " + jobOutputChunk.write());
            boost::lock_guard<boost::mutex> lock(completionMutex);
            operationCompleted = true;
            completionCV.notify_one();
            return false;
         }
         
         jobOutput += output;
         return true;
      };

      auto onError = [=](const Error& error)
      {
         onLauncherRpcError(pConnection, error);
      };

      rstudio::job_launcher::client::StreamHandlePtr pStreamHandle;
      Error streamError = launcherClient()->getJobOutput(pJob->id, username, onJobOutput, onError, &pStreamHandle);
      if (streamError)
      {
         onError(streamError);
         return;
      }
   };

   submitJob(username, pConnection, job, false, false, false, jobCompletionHandler);

   // Wait for completion with timeout
   boost::unique_lock<boost::mutex> lock(completionMutex);
   bool success = completionCV.wait_for(lock, boost::chrono::seconds(timout), [&operationCompleted]{ return operationCompleted; });

   if (!success) {
      *timedOut = true;
      Error timeoutError = systemError(boost::system::errc::timed_out,
                                       "Inspection job timed out",
                                       ERROR_LOCATION);
      onLauncherRpcError(pConnection, timeoutError);
      return;
   }

   if (jobOutput.empty())
   {
      Error outputError = systemError(boost::system::errc::no_message,
                                      "Inspection job returned no output, check logs for errors.",
                                      ERROR_LOCATION);
      onLauncherRpcError(pConnection, outputError);
      return;
   }

   // Parse the JSON output
   json::Object jobOutputObj;
   Error parseError = jobOutputObj.parse(jobOutput);
   if (parseError)
   {
      onLauncherRpcError(pConnection, parseError);
      return;
   }

   // Check if the output contains an error field
   std::string errorMsg;
   Error readErrorField = json::getOptionalParam(jobOutputObj, "error", std::string(), &errorMsg);
   if (readErrorField)
   {
      onLauncherRpcError(pConnection, readErrorField);
      return;
   }

   if (!errorMsg.empty())
   {
      Error inspectionError = systemError(boost::system::errc::invalid_argument,
                                         errorMsg,
                                         ERROR_LOCATION);
      onLauncherRpcError(pConnection, inspectionError);
      return;
   }

   json::Array runtimeCreatesArray;
   json::Array interpreters;
   if (json::readObject(jobOutputObj, "interpreters", interpreters) == Success())
   {
      for (size_t i = 0; i < interpreters.getSize(); i++)
      {
         json::Value interpreterValue = interpreters[i];
         if (!interpreterValue.isObject())
            continue;

         json::Object interpreterObj = interpreterValue.getObject();

         // Extract the common required fields
         std::string type, executable, rootExecutable, version, source;
         Error readError = json::readObject(interpreterObj,
                                         "type", type,
                                         "executable", executable,
                                         "root_executable", rootExecutable,
                                         "version", version,
                                         "source", source);
         if (readError)
            continue;

         RuntimeLanguage language;
         if (type == "python")
         {
            language = RuntimeLanguage::Python;
         }
         else if (type == "r")
         {
            language = RuntimeLanguage::R;
         }
         else {
            LOG_WARNING_MESSAGE("Unknown interpreter type returned from inspection job: " + type);
         }
         
         RuntimeCreate runtimeCreate;
         runtimeCreate.clusterName = clusterName;
         runtimeCreate.resourceId = resourceId;
         runtimeCreate.language = language;
         runtimeCreate.displayName = (language == RuntimeLanguage::Python ? "Python " : "R ") + version;
         runtimeCreate.source = source;
         // path is the main executable within the runtime - this may be a symlink
         runtimeCreate.path = executable;
         // rootExecutable is the actual interpreter binary - this may be the same as path or the resolved path is path is a symlink
         runtimeCreate.executable = rootExecutable;

         core::Result<json::Object> runtimeJsonResult = runtimeCreateToJson(runtimeCreate);
         if (runtimeJsonResult)
            runtimeCreatesArray.push_back(runtimeJsonResult.value());
      }
   }

   // Send the array directly in the response without JSON-RPC wrapper
   pConnection->response().setNoCacheHeaders();
   pConnection->response().setContentType(json::kJsonContentType);
   pConnection->response().setBody(runtimeCreatesArray.write());
   pConnection->writeResponse();
}

void stopJobFromApi(const std::string& username,
                    const std::string& jobId,
                    const std::string& operation,
                    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);

   auto onComplete = [=]()
   {
      json::JsonRpcResponse response;
      response.setResult(true);

      json::setJsonRpcResponse(response, &pConnection->response());
      pConnection->writeResponse();
   };

   Error error = launcherClient()->commandJob(
       jobId, username, operation, onComplete, onError);
   if (error)
   {
      onError(error);
      return;
   }
}

void startJobOutputStreamFromApi(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    std::string jobId)
{
   doStartJobOutputStream(
       username, pConnection, HttpStream, std::string() /* sessionId */, jobId);
}

void sendLaunchSession(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    const r_util::SessionContext& context,
    const json::JsonRpcRequest& jsonRequest,
    LaunchSessionResponseHandler responseHandler,
    const json::Array& startHooks,
    const json::Array& stopHooks,
    const json::Array& environment,
    const std::string& openFile)
{
   auto onLaunch = [=](const http::Response& response)
   {
      if (response.statusCode() == http::status::Ok)
      {
         LOG_DEBUG_MESSAGE("-- session launch from rpc successful for: " + pConnection->request().debugInfoFinal());

         responseHandler(username, pConnection, true, Success());
      }
      else
      {
         // failed to submit job. Generate nice error for client and detailed
         // log for admin
         Error error = handleOnLaunchError(response);
         error.addProperty("details",
                           "Invalid launcher response: " + response.body());
         error.addProperty("http status code", response.statusCode());
         if (!handleLicenseError(pConnection, error))
         {
            json::setJsonRpcError(error, &pConnection->response(), true);
         }
         LOG_ERROR(error);
         bool rowDeleted = false;
         Error dbError = storage::recordSessionTerminated(context.scope.id(), context.username, std::string(), rstudio::job_launcher::impls::Job::Status::Failed, -1, false, &rowDeleted);
         if (dbError)
            LOG_ERROR(dbError);
         pConnection->writeResponse();
      }
   };

   auto onError = [=](const Error& error)
   {
      LOG_ERROR(error);
      bool rowDeleted = false;
      Error dbError = storage::recordSessionTerminated(context.scope.id(), context.username, std::string(), rstudio::job_launcher::impls::Job::Status::Failed, -1, false, &rowDeleted);
      if (dbError)
         LOG_ERROR(dbError);

      // propagate error to client
      if (!handleLicenseError(pConnection, error))
      {
         json::setJsonRpcError(error, &pConnection->response(), true);
      }
      pConnection->writeResponse();
   };

   LOG_DEBUG_MESSAGE("- Launching session from rpc request for: " +
                     context.username + " id: " + context.scope.id());

   LaunchParameters launchParams;
   json::Value jsonParams;
   auto paramIter = jsonRequest.kwparams.find("launch_parameters");
   if (paramIter != jsonRequest.kwparams.end() &&
       (*paramIter).getValue().isObject())
   {
      Error error = LaunchParameters::fromJson(
          (*paramIter).getValue().getObject(), &launchParams);
      if (error)
         LOG_ERROR(error);
   }
   std::string projectName = launchParams.name();
   core::system::Options extractedEnvironment;
   Error error = extractEnvironment(context,
                                    startHooks,
                                    stopHooks,
                                    environment,
                                    projectName,
                                    extractedEnvironment);
   if (error)
   {
      LOG_ERROR(error);

      // propagate error to client
      if (!handleLicenseError(pConnection, error))
      {
         json::setJsonRpcError(error, &pConnection->response(), true);
      }
      pConnection->writeResponse();
   }

   // try ppm for repos
   core::system::Options extraArgs;
   if (usingPPM())
   {
      std::string ppmRepoUrl = getRepoUrl();
      extractedEnvironment.push_back(std::make_pair("PWB_PPM_REPO_URL", ppmRepoUrl));

      boost::optional<core::FilePath> ppmKeyPath = getPPMAuthKeyPath();
      if(ppmKeyPath) {
         http::URL ppmUrl = getPPMURL();
         extractedEnvironment.push_back(std::make_pair("PWB_PPM_API_KEY_PATH", ppmKeyPath.value().getAbsolutePath()));
         extractedEnvironment.push_back(std::make_pair("PWB_PPM_HOST_NAME", ppmUrl.host()));

         // Pass metadata keys as environment variables
         std::string metadataKey = getServerStringOption(kPositPackageManagerMetadataKey);
         if (!metadataKey.empty()) {
            extractedEnvironment.push_back(std::make_pair("PWB_PPM_METADATA_KEY", metadataKey));
            
            // Use display name if provided, otherwise fall back to key name
            std::string displayName = getServerStringOption(kPositPackageManagerMetadataKeyDisplayName);
            if (displayName.empty()) {
               displayName = metadataKey;
            }
            extractedEnvironment.push_back(std::make_pair("PWB_PPM_METADATA_KEY_DISPLAY_NAME", displayName));
         }
      }
   }

   // launch the session!
   bool launched;
   Error launchError = sessionManager().launchSession(pConnection->ioContext(),
                                                      context,
                                                      jsonRequest,
                                                      pConnection->request(),
                                                      launched,
                                                      extractedEnvironment,
                                                      onLaunch,
                                                      onError,
                                                      openFile, 
                                                      extraArgs);

   if (launchError)
   {
      launchError.addProperty("description", "Error launching job");
      LOG_ERROR(launchError);

      json::setJsonRpcError(launchError, &pConnection->response(), true);
      pConnection->writeResponse();
   }
   else if (!launched) // Found a recent launch of this session
   {
      if (job_launcher::launcherSessionsEnabled(false) &&
          load_balancer::isLoadBalanced())
      {
         LOG_DEBUG_MESSAGE("- Checking for session jobs user: " +
                           context.username + " id: " + context.scope.id());

         // See if there is a job for the session because pendingLaunches may
         // not have been removed if the rpc requests for the session were
         // handled by a different rserver than the one that launched it
         Error jobError = launcherClient()->getSessionJob(
             context.scope.id(),
             username,
             true,
             false,
             [=](const rstudio::job_launcher::impls::JobPtr& pJob)
             {
                LOG_DEBUG_MESSAGE("-- found running session job - not "
                                  "relaunching session for: " +
                                  context.username +
                                  " id: " + context.scope.id());

                // Returning false here to indicate that we did not launch the
                // session because we found one already running
                responseHandler(username, pConnection, false, Success());
             },
             [=](const Error& error)
             {
                bool notFoundError =
                    error.getCode() ==
                    rstudio::job_launcher::client::errc::ObjectNotFound;
                if (!notFoundError)
                   LOG_ERROR(error);
                else
                   LOG_DEBUG_MESSAGE(
                       "-- no session job found - re-launching session for: " +
                       context.username + " id: " + context.scope.id());

                sessionManager().removePendingLaunch(context);

                bool launched;

                // Retry the launch now that we know it's not pending
                Error launchError =
                    sessionManager().launchSession(pConnection->ioContext(),
                                                   context,
                                                   jsonRequest,
                                                   pConnection->request(),
                                                   launched,
                                                   extractedEnvironment,
                                                   onLaunch,
                                                   onError);

                if (launchError)
                {
                   LOG_ERROR(launchError);

                   json::setJsonRpcError(error, &pConnection->response(), true);
                   pConnection->writeResponse();
                }
                else if (!launched)
                {
                   responseHandler(username, pConnection, false, Success());
                }
             });
      }
      else // pendingLaunches is accurate so no need to check for session jobs
      {
         LOG_DEBUG_MESSAGE(
             "Did not launch session job user due to recent launch: " +
             context.username + " id: " + context.scope.id());

         // Returning false here to indicate that we did not launch the session
         // because we found one already running
         responseHandler(username, pConnection, false, Success());
      }
   }
}

void doGetAuditedJobDetails(
    const std::string& username,
    const std::string& auditedJobId,
    const ResponseFormat& responseType,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   http::ErrorHandler onError =
       boost::bind(onLauncherRpcError, pConnection, _1);
   http::ErrorHandler onAuditedJobsError =
       boost::bind(onAuditedJobsRpcError, pConnection, _1);
   LOG_DEBUG_MESSAGE("Getting audited job details for: " + auditedJobId);

   auto result = auditedJobStore().getJobById(
       auditedJobId, username /** withOwnerUsername */);
   if (!result)
   {
      onAuditedJobsError(result.error());
      return;
   }

   boost::optional<AuditedJob> maybeAuditedJob = result.value();
   if (!maybeAuditedJob)
   {
      Error error = core::Error(boost::system::errc::invalid_argument,
                                "Audited job not found: " + auditedJobId,
                                ERROR_LOCATION);
      error.addProperty("statusCode", static_cast<int>(http::status::NotFound));
      onAuditedJobsError(error);
      return;
   }

   AuditedJob auditedJob = maybeAuditedJob.value();
   if (auditedJob.status != AuditedJobStatus::COMPLETED)
   {
      // audit details can only be retrieved for completed jobs
      Error error = core::Error(boost::system::errc::invalid_argument,
                                "Audited job is not completed: " + auditedJobId,
                                ERROR_LOCATION);
      error.addProperty("statusCode", static_cast<int>(http::status::Conflict));
      onAuditedJobsError(error);
      return;
   }

   std::string rootJobPath = getDefaultJobAuditDetailsPath(auditedJob.id);
   auto detailsResult = getAuditDetails(rootJobPath);
   if (!detailsResult)
   {
      onAuditedJobsError(detailsResult.error());
      return;
   }
   AuditDetails auditDetails = detailsResult.value();
   const std::string& signature = auditDetails.signature;
   const std::string& summary = auditDetails.environmentSummary;
   const std::string& userDefinedData = auditDetails.userDefinedData;

   json::Object scriptOutputObj;
   if (!signature.empty())
   {
      std::string signatureBase64;
      Error error = core::base64::encode(signature, &signatureBase64);
      if (error)
      {
         error.addProperty("description", "Failed to base64 encode signature.");
         onAuditedJobsError(error);
         return;
      }

      // Over time there may be multiple valid public keys due to key rotation.
      // So we check them all.
      std::string publicKeyPaths =
          getServerStringOption(kAuditedJobsPublicKeyPaths);
      std::vector<std::string> publicKeyPathList;
      boost::split(publicKeyPathList, publicKeyPaths, boost::is_any_of(","));

      bool verified = false;
      std::string verificationError =
          "No public key found that matches the signature.";
      std::string publicKeyId = "";
      int keyCount = 0;
      for (const std::string& publicKeyPath : publicKeyPathList)
      {
         FilePath publicKeyFilePath = FilePath(publicKeyPath);
         if (!publicKeyFilePath.exists())
         {
            Error error =
                core::Error(boost::system::errc::invalid_argument,
                            "Public key file not found: " + publicKeyPath,
                            ERROR_LOCATION);
            onAuditedJobsError(error);
            return;
         }

         std::string publicKey = file_utils::readFile(publicKeyFilePath);
         Error error = core::system::crypto::rsaVerify(
             auditDetails.jobOutput, signature, publicKey);
         keyCount++;
         if (error)
         {
            // if we fail to verify try the next key.
            LOG_DEBUG_MESSAGE("Public key " + publicKeyPath +
                              " does not match the signature of audited_job " + auditedJobId + " " + std::to_string(keyCount) + " of " + std::to_string(publicKeyPathList.size()) + " keys");
            continue;
         }

         std::string publicKeyIdTmp;
         error = core::system::crypto::sha256(publicKey, &publicKeyIdTmp);
         if (error)
         {
            error.addProperty("description", "Failed to hash public key.");
            onAuditedJobsError(error);
            return;
         }
         error = core::base64::encode(publicKeyIdTmp, &publicKeyIdTmp);
         if (error)
         {
            error.addProperty("description",
                              "Failed to base64 encode public key id.");
            onAuditedJobsError(error);
            return;
         }

         verified = true;
         verificationError = "";
         publicKeyId = publicKeyIdTmp;
         LOG_DEBUG_MESSAGE("Public key " + publicKeyPath +
                           " matches the signature of audited_job " +
                           auditedJobId);
         break;
      }

      json::Object signatureDetails;
      signatureDetails["signature"] = signatureBase64;
      signatureDetails["algorithm"] = "RSA-SHA256";
      signatureDetails["verified"] = verified;
      signatureDetails["public_key_id"] = publicKeyId;
      signatureDetails["verification_error"] = verificationError;

      scriptOutputObj["signing"] = signatureDetails;
   }
   if (!userDefinedData.empty())
   {
      json::Value userDefinedDataVal;
      Error error = userDefinedDataVal.parse(userDefinedData);
      if (error)
      {
         error.addProperty("description", "Failed to parse user defined data");
         onAuditedJobsError(error);
         return;
      }
      if (!userDefinedDataVal.isArray())
      {
         error = core::Error(boost::system::errc::invalid_argument,
                             "Expected array for user defined data",
                             ERROR_LOCATION);
         onAuditedJobsError(error);
         return;
      }
      json::Array userDefinedDataArr = userDefinedDataVal.getArray();
      scriptOutputObj["user_defined_data"] = userDefinedDataArr;
   }

   json::Object detailsObj;
   detailsObj["script_output"] = scriptOutputObj;

   json::Object environmentObj;
   if (!summary.empty())
   {
      json::Object summaryObj;
      json::Value summaryVal;
      Error error = summaryVal.parse(summary);
      if (error)
      {
         error.addProperty("description",
                           "Failed to parse environment summary");
         onAuditedJobsError(error);
         return;
      }
      if (!summaryVal.isObject())
      {
         error = core::Error(boost::system::errc::invalid_argument,
                             "Expected object for environment summary",
                             ERROR_LOCATION);
         onAuditedJobsError(error);
         return;
      }
      summaryObj = summaryVal.getObject();
      environmentObj["summary"] = summaryObj;
      detailsObj["environment"] = environmentObj;
   }

   if (responseType == ResponseFormat::HTTP)
   {
      json::Object resultObj;
      resultObj["audit_details"] = detailsObj;
      json::setJsonRpcResult(resultObj, &pConnection->response());
   }
   else
   {
      json::JsonRpcResponse response;
      response.setField("audit_details", detailsObj);
      response.setResult(true);
      json::setJsonRpcResponse(response, &pConnection->response());
   }

   LOG_DEBUG_MESSAGE("Sending getAuditedJobDetails response " + auditedJobId +
                     " for " + pConnection->request().debugInfo());

   pConnection->writeResponse();
}

void doDownloadAuditedJobDetails(
    const std::string& username,
    const std::string& auditedJobId,
    const ResponseFormat& responseType,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   http::ErrorHandler onError =
       boost::bind(onAuditedJobsRpcError, pConnection, _1);
   LOG_DEBUG_MESSAGE("Downloading audited job details for: " + auditedJobId);

   auto result = auditedJobStore().getJobById(
       auditedJobId, username /** withOwnerUsername */);
   if (!result)
   {
      onError(result.error());
      return;
   }

   boost::optional<AuditedJob> maybeAuditedJob = result.value();
   if (!maybeAuditedJob)
   {
      Error error = core::Error(boost::system::errc::invalid_argument,
                                "Audited job not found: " + auditedJobId,
                                ERROR_LOCATION);
      error.addProperty("statusCode", static_cast<int>(http::status::NotFound));
      onError(error);
      return;
   }

   AuditedJob auditedJob = maybeAuditedJob.value();
   if (auditedJob.status != AuditedJobStatus::COMPLETED)
   {
      // audit details can only be retrieved for completed jobs
      Error error = core::Error(boost::system::errc::invalid_argument,
                                "Audited job is not completed: " + auditedJobId,
                                ERROR_LOCATION);
      error.addProperty("statusCode", static_cast<int>(http::status::Conflict));
      onError(error);
      return;
   }

   auto storagePath = storageUriToFilePath(auditedJob);
   if (!storagePath)
   {
      onError(storagePath.error());
      return;
   }

   // Compress the entire job folder
   FilePath zipFilePath;
   Error error = FilePath::tempFilePath(".zip", zipFilePath);

   error = zip::createZip(storagePath.value(),
                          zipFilePath.getAbsolutePath(),
                          false /* includeRootDir */);

   if (error)
   {
      onError(error);
      return;
   }

   // Read the compressed file content
   std::string zipContent = file_utils::readFile(zipFilePath);
   if (zipContent.empty())
   {
      error = core::Error(boost::system::errc::no_such_file_or_directory,
                          "Failed to read zip file: " +
                              zipFilePath.getAbsolutePath(),
                          ERROR_LOCATION);
      onError(error);
      return;
   }

   // Set the response headers and body
   http::Response& response = pConnection->response();
   response.setHeader("Content-Type", "application/zip");
   response.setHeader("Content-Disposition",
                      "attachment; filename=\"audited_job_details-" +
                          auditedJobId + ".zip\"");
   response.setHeader("Content-Length", std::to_string(zipContent.size()));
   response.setBody(zipContent);

   LOG_DEBUG_MESSAGE("Sending downloadAuditedJobDetails response " +
                     auditedJobId + " for " +
                     pConnection->request().debugInfo());

   pConnection->writeResponse();
}

void getAuditedJobDetailsFromApi(
    const std::string& username,
    const std::string& auditedJobId,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   doGetAuditedJobDetails(
       username, auditedJobId, ResponseFormat::HTTP, pConnection);
}

void getAuditedJobDetails(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   std::string auditedJobId;
   Error error = json::readParams(jsonRequest.params, &auditedJobId);
   if (error)
   {
      error.addProperty("statusCode",
                        static_cast<int>(http::status::BadRequest));
      onAuditedJobsRpcError(pConnection, error);
      return;
   }
   doGetAuditedJobDetails(
       username, auditedJobId, ResponseFormat::RPC, pConnection);
}

void downloadAuditedJobDetails(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest jsonRequest;
   if (!validateRpcRequest(pConnection, &jsonRequest))
      return;

   std::string auditedJobId;
   Error error = json::readParams(jsonRequest.params, &auditedJobId);
   if (error)
   {
      error.addProperty("statusCode",
                        static_cast<int>(http::status::BadRequest));
      onAuditedJobsRpcError(pConnection, error);
      return;
   }

   doDownloadAuditedJobDetails(
       username, auditedJobId, ResponseFormat::RPC, pConnection);
}

void handleGetComputeEnvs(
    const std::string& username,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   handleLauncherInfo(username, pConnection, true);
}

void populateClusterCache(core::json::Array& clusters)
{
   s_clusterCacheMutex.lock();

   s_clusterCache.clear();
   for (const json::Value& val : clusters)
   {
      const json::Object& cluster = val.getObject();

      std::string name;
      std::string type;
      Error err = json::readObject(cluster, "name", name, "type", type);
      if (err)
      {
         LOG_DEBUG_MESSAGE("Failed to read cluster info for cache: " +
                           err.asString());
      }
      else
      {
         LOG_DEBUG_MESSAGE("Inserting cluster " + name + " of type " + type +
                           " into cache");
         s_clusterCache.insert({name, type});

         // This warning is logged in addition to the standard FeatureGate
         // warning to provide additional context about the specific
         // configuration causing the error
         if (!isLocalClusterType(type) &&
             !gatekeeper::isFeatureAllowed(core::gatekeeper::OffHostExecution))
            LOG_WARNING_MESSAGE(
                "Cluster " + name + " of type " + type +
                " is not local, and your license does not support off-host"
                " execution.");
      }
   }

   s_clusterCacheMutex.unlock();
}

bool hasOnlyLocalClusterType()
{
   s_clusterCacheMutex.lock();
   bool onlyLocal = true;
   for (const auto& cluster : s_clusterCache)
   {
      if (!isLocalClusterType(cluster.second))
      {
         onlyLocal = false;
         break;
      }
   }
   s_clusterCacheMutex.unlock();
   return onlyLocal;
}

bool isLocalClusterType(const std::string& clusterType)
{
   std::string lowerType = boost::to_lower_copy(clusterType);
   return lowerType == "local";
}

bool isLocalClusterName(const std::string& name)
{
   std::string clusterType;
   Error error = getTypeForClusterName(name, clusterType);
   if (error)
   {
      error.addProperty("description",
                        "Cluster type not found in cache for isLocalCluster");
      LOG_ERROR(error);
   }
   return !error && isLocalClusterType(clusterType);
}

bool isKubernetesClusterType(const std::string& clusterType)
{
   std::string lowerType = boost::to_lower_copy(clusterType);
   return lowerType == kLauncherPluginTypeKubernetes;
}

bool isKubernetesClusterName(const std::string& name)
{
   std::string clusterType;
   Error error = getTypeForClusterName(name, clusterType);
   if (error)
   {
      error.addProperty(
          "description",
          "Cluster type not found in cache for isKubernetesCluster");
      LOG_ERROR(error);
   }
   return !error && isKubernetesClusterType(clusterType);
}

std::vector<std::string> getPluginTypes()
{
   s_clusterCacheMutex.lock();
   std::vector<std::string> types;
   for (const auto& cluster : s_clusterCache)
   {
      types.push_back(cluster.second);
   }
   s_clusterCacheMutex.unlock();
   return types;
}

bool validateRpcRequest(
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    json::JsonRpcRequest* pOutRequest)
{
   // validate RPC request
   json::JsonRpcRequest jsonRequest;
   Error error = json::parseJsonRpcRequest(
       pConnection->request().body(), pOutRequest ? pOutRequest : &jsonRequest);
   if (error)
   {
      LOG_ERROR_MESSAGE("Failed to validate rpc request with body: " +
                        pConnection->request().body());
      LOG_ERROR(error);
      json::setJsonRpcError(error, &pConnection->response());
      pConnection->writeResponse();
      return false;
   }

   return true;
}

Error initialize()
{
   // Forward an RPC bound for a launcher session
   session_rpc::addHandler("/" kRpcLauncherSessionBaseUri "/",
                           boost::bind(&handleSessionRpc, _1, _2));

   // Accept job-launcher calls, formatted as JsonRpc, via session-rpc or
   // via HTTP to server URL (with login cookies)
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/shutdown_session",
                                    boost::bind(&stopSession, false, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/kill_session",
                                    boost::bind(&stopSession, true, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/kill_all_sessions",
                                    boost::bind(&killAllSessions, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/suspend_all_sessions",
                                    boost::bind(&suspendAllSessions, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/launch_session",
                                    boost::bind(&launchSession, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/get_sessions",
                                    boost::bind(&getSessions, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/get_info",
                                    boost::bind(&getLauncherInfo, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/submit_job",
                                    boost::bind(&submitJobRpc, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/submit_audited_job",
                                    boost::bind(&submitAuditedJobRpc, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/api_submit_job",
                                    boost::bind(&apiSubmitJobRpc, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/get_jobs",
                                    boost::bind(&getJobs, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/get_job",
                                    boost::bind(&getJobState, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/get_audited_job",
                                    boost::bind(&getAuditedJobState, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/get_auditing_details",
                                    boost::bind(&getAuditedJobDetails, _1, _2));
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/download_audited_job_details",
       boost::bind(&downloadAuditedJobDetails, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/control_job",
                                    boost::bind(&controlJob, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/get_user_details",
                                    boost::bind(&getUserDetails, _1, _2));
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/status_stream",
       boost::bind(&startJobStatusStream, _1, _2, HttpStream));
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/audited_job_status_stream",
       boost::bind(&startAuditedJobStatusStream, _1, _2, HttpStream));
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/start_status_stream",
       boost::bind(&startJobStatusStream, _1, _2, DistEvtStream));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/stop_status_stream",
                                    boost::bind(&stopStatusStream, _1, _2));
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/output_stream",
       boost::bind(&startJobOutputStream, _1, _2, HttpStream));
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/audited_job_output_stream",
       boost::bind(&startAuditedJobOutputStream, _1, _2));
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/start_output_stream",
       boost::bind(&startJobOutputStream, _1, _2, DistEvtStream));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/stop_output_stream",
                                    boost::bind(&stopOutputStream, _1, _2));
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/resource_utilization_stream",
       boost::bind(&startJobResourceUtilizationStream, _1, _2, HttpStream));
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/audited_job_resource_utilization_stream",
       boost::bind(&startAuditedJobResourceUtilizationStream, _1, _2));
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/start_resource_utilization_stream",
       boost::bind(&startJobResourceUtilizationStream, _1, _2, DistEvtStream));
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/stop_resource_utilization_stream",
       boost::bind(&stopResourceUtilizationStream, _1, _2));
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/get_session_resource_utilization",
       boost::bind(&getSessionResourceUtilization, _1, _2));
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/session_status",
                                    boost::bind(&sessionStatusRpc, _1, _2));
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/distribute_session_event",
       boost::bind(&sendDistributedEventsRpc, _1, _2));

   // forward monitor calls to the monitor process
   // distributed sessions cannot connect to the monitor directly as it runs
   // over Unix domain socket so they send the request to us first, and we must
   // proxy it
   session_rpc::addHttpProxyHandler("/monitor",
                                    boost::bind(&proxyMonitorRequest, _2));

   // endpoint that returns the encrypted password for the session' user
   session_rpc::addHttpProxyHandler("/job_launcher_rpc/get_session_password",
                                    boost::bind(&getSessionPassword, _1, _2));

   // special test RPC endpoint for connectivity testing
   session_rpc::addHttpProxyHandler(
       "/job_launcher_rpc/test", boost::bind(&sendStreamOperationSuccess, _2));

   s_maxStreamsPerUser = getServerIntOption(kMaxStreamsPerUser, 3);

   return Success();
}

bool deleteStaleStreams()
{
   int numStatusCulled = 0, numOutputCulled = 0, numResourceCulled = 0;

   int numStatusTotal = doDeleteStaleStreams(
       s_jobStatusHttpConns, "job status", numStatusCulled);
   int numOutputTotal = doDeleteStaleStreams(
       s_jobOutputHttpConns, "job output", numOutputCulled);
   int numResourceTotal =
       doDeleteStaleStreams(s_jobResourceUtilizationHttpConns,
                            "job resource util",
                            numResourceCulled);

   if (numStatusTotal || numOutputTotal || numResourceTotal ||
       numStatusCulled || numOutputCulled || numResourceCulled)
      LOG_DEBUG_MESSAGE(
          "Http stream connections: closed/total for: job status: " +
          std::to_string(numStatusCulled) + "/" +
          std::to_string(numStatusTotal) +
          ", job output: " + std::to_string(numOutputCulled) + "/" +
          std::to_string(numOutputTotal) +
          ", resource util: " + std::to_string(numResourceCulled) + "/" +
          std::to_string(numResourceTotal));

   return true;
}

} // namespace rpc
} // namespace job_launcher
} // namespace server
} // namespace rstudio
