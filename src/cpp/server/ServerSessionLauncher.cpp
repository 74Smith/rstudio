/*
 * ServerSessionLauncher.cpp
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

#include "ServerSessionLauncher.hpp"

#include <string>
#include <queue>

#include <boost/date_time/c_local_time_adjustor.hpp>
#include <boost/function.hpp>
#include <boost/shared_ptr.hpp>

#include <core/Thread.hpp>
#include <server_core/SecureDictionary.hpp>

#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>

#include <core/activation/Activation.hpp>
#include <core/http/Cookie.hpp>
#include <core/http/HeaderCookieConstantsOverlay.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>
#include <core/LogOptions.hpp>
#include <core/DateTime.hpp>

#include <core/system/Crypto.hpp>
#include <core/system/Xdg.hpp>
#include <core/system/encryption/Encryption.hpp>
#include <core/SocketRpc.hpp>

#include <server_core/ServerLicense.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <server_core/sessions/ActiveSessions.hpp>
#include <server_core/launcher/LauncherConstants.hpp>
#include <monitor/MonitorConstants.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerAuthHandlerOverlay.hpp>
#include <server/ServerProcessMonitor.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPasswordManager.hpp>
#include <server/ServerErrorCategory.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPaths.hpp>
#include <server/ServerObject.hpp>

#include <server/session/ServerSessionManager.hpp>
#include <server/session/ServerSessionRpc.hpp>

#include <session/SessionOptionsOverlay.hpp>

#include "../load_balancer/LoadBalancer.hpp"
#include "ServerActivation.hpp"
#include "ServerJobLauncher.hpp"
#include "ServerJobLauncherRpc.hpp"
#include "ServerMetrics.hpp"
#include "ServerPAMAuth.hpp"
#include "ServerUserProfiles.hpp"

#include "job_launcher/Job.hpp"


using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace session_launcher {

namespace {

boost::mutex s_licenseMutex;
std::multiset<std::string> s_pendingLaunchCount;

bool useJobLauncher()
{
   return getServerBoolOption(kLauncherSessionsEnabled) &&
          server::activation::launcherEnabled();
}

bool launcherSsl()
{
   return getServerBoolOption(kLauncherUseSsl) &&
         server_core::license::isProfessionalEdition();
}

void removePendingLaunch(const std::string& username)
{
   int maxSessions = core::activation::sessions();

   using namespace user_profiles;
   UserProfile profile = profileForUser(username);
   if (maxSessions > 0 || (profile.sessionLimit != boost::none && profile.sessionLimit > 0))
   {
      LOCK_MUTEX(s_licenseMutex)
      {
         // delete one entry for the user
         std::multiset<std::string>::iterator it = s_pendingLaunchCount.lower_bound(username);
         if (it != s_pendingLaunchCount.end() && *it == username)
            s_pendingLaunchCount.erase(it);
      }
      END_LOCK_MUTEX
   }
}

void handleJobLauncherLaunchResponse(bool licenseLimitedSession,
                                     const std::string& username,
                                     const http::ResponseHandler& handler,
                                     const http::Response& response)
{
   if (licenseLimitedSession)
      removePendingLaunch(username);

   handler(response);
}

void handleLaunchResponse(bool licenseLimitedSession,
                          const std::string& username,
                          const http::Response& response)
{
   if (licenseLimitedSession)
      removePendingLaunch(username);
}

void handleJobLauncherLaunchError(bool licenseLimitedSession,
                                  const std::string& username,
                                  const http::ErrorHandler& handler,
                                  const Error& error)
{
   if (licenseLimitedSession)
      removePendingLaunch(username);

   handler(error);
}

void handleLaunchError(bool licenseLimitedSession,
                       const std::string& username,
                       const Error& error)
{
   if (!http::isConnectionTerminatedError(error))
   {
      if (error.getCode() == core::json::errc::LaunchParametersMissing)
      {
         // quietly log this - it happens frequently in normal flow and generally leads
         // to unnecessary worry that there is something wrong when there isn't
         LOG_DEBUG_MESSAGE("Launch params missing for session " + error.getProperty("session"));
      }
      else
      {
         LOG_ERROR(error);
      }
   }

   if (licenseLimitedSession)
      removePendingLaunch(username);
}

Error addCredentials(r_util::SessionLaunchProfile* pProfile)
{
   if (passwordManager().isActive())
   {
      if (useJobLauncher())
      {
         bool securePasswordTransmit = launcherSsl() || job_launcher::isLauncherLocal();
         if (!securePasswordTransmit)
         {
            // if we are launching sessions through the job launcher, we can only safely forward
            // the user's password over an SSL connection, otherwise it could be sniffed
            // if SSL is not enabled, do not forward the password
            return Success();
         }
      }

      // do we have a password?
      const char * pw = passwordManager().get(pProfile->context.username);
      if (pw == NULL)
         return Error(errc::AuthenticationError, ERROR_LOCATION);

      // it is still valid?
      if (!pam_auth::pamLogin(pProfile->context.username, pw))
         return Error(errc::AuthenticationError, ERROR_LOCATION);

      // okay, add it to the profile
      pProfile->password = std::string(pw);
   }

   return Success();
}

core::Error writeSessionLaunchProfile(const r_util::SessionLaunchProfile& profile,
                                      std::string* pStr)
{
   // make a copy of the profile so we can modify it
   r_util::SessionLaunchProfile launchProfile = profile;

   // add credentials if necessary
   Error error = addCredentials(&launchProfile);
   if (error)
      return error;

   // write the profile as json
   using namespace r_util;
   json::Object profileJson = sessionLaunchProfileToJson(launchProfile);
   std::ostringstream ostr;
   profileJson.write(ostr);

   *pStr = ostr.str();
   return Success();
}

std::vector<std::string> getLauncherArgs(bool usePam)
{
   std::vector<std::string> args;
   args.push_back("--server-user");
   args.push_back(server::options().serverUser());
   args.push_back("--" kServerProjectSharing);
   args.push_back(server::getServerStringOption(kServerProjectSharing));
   args.push_back("--" kSharedStoragePath);
   args.push_back(server::options().getOverlayOption(kSharedStoragePath));

   if (usePam)
   {
      args.push_back("--pam-sessions-enabled");
      args.push_back("1");

      args.push_back("--pam-profile");
      args.push_back(server::getServerStringOption(kAuthPamSessionsProfile));
      args.push_back("--pam-sessions-close");
      args.push_back(server::getServerStringOption(kAuthPamSessionsClose));
      args.push_back("--pam-sessions-require-password-prompt");
      args.push_back(server::options().authPamRequirePasswordPrompt() ? "1" : "0");
   }
   else
   {
      args.push_back("--pam-sessions-enabled");
      args.push_back("0");
   }

   return args;
}

Error jobLauncherSessionLaunch(boost::asio::io_context& ioContext,
                               const r_util::SessionLaunchProfile& profile,
                               const json::JsonRpcRequest& jsonRequest,
                               const http::Request& request,
                               bool licenseLimitedSession,
                               const http::ResponseHandler& onLaunch,
                               const http::ErrorHandler& onError)
{
   // add credentials (if possible) to the launch profile
   r_util::SessionLaunchProfile launchProfile = profile;

   Error error = addCredentials(&launchProfile);
   if (error)
      return error;

   http::ResponseHandler launchFunc;
   if (onLaunch)
      launchFunc = boost::bind(handleJobLauncherLaunchResponse, licenseLimitedSession, profile.context.username, onLaunch, _1);
   else
      launchFunc = boost::bind(handleLaunchResponse, licenseLimitedSession, profile.context.username, _1);

   http::ErrorHandler errorFunc;
   if (onError)
      errorFunc = boost::bind(handleJobLauncherLaunchError, licenseLimitedSession, profile.context.username, onError, _1);
   else
      errorFunc = boost::bind(handleLaunchError, licenseLimitedSession, profile.context.username, _1);

   job_launcher::LaunchParameters launchParams;
   std::string sessionUrl;

   error = getLaunchParameters(jsonRequest, &launchParams);
   if (error)
   {
      error.addProperty("session", profile.context.scope.id());
      return error;
   }

   error = job_launcher::launchSession(launchProfile,
                                       getJobLauncherArgs(launchParams),
                                       jsonRequest,
                                       request,
                                       launchFunc,
                                       errorFunc);

   if (error)
   {
      handleLaunchError(licenseLimitedSession, profile.context.username, error);
      return error;
   }

   return Success();
}

Error checkSessionLimit(const std::vector<server_core::sessions::SessionInfo>& activeSessions,
                        const std::string& username,
                        bool* pSoftUserLimitReached)
{
   int maxSessions = core::activation::sessions();

   using namespace user_profiles;
   UserProfile profile = profileForUser(username);

   LOCK_MUTEX(s_licenseMutex)
   {
      if (maxSessions > 0)
      {
         int numSessions = activeSessions.size();
         int pendingSessions = static_cast<int>(s_pendingLaunchCount.size());

         // total running sessions + other launching sessions + this attempt
         if (numSessions + pendingSessions + 1 > maxSessions)
         {
            // maximum amount of sessions has been hit
            Error error = systemError(boost::system::errc::operation_not_permitted,
                                       "The maximum amount of concurrent sessions (" +
                                          safe_convert::numberToString(maxSessions) + ") "
                                          "for this license has been reached",
                                       ERROR_LOCATION);
            error.addProperty("licenseError", "sessions");
            return error;
         }
      }

      if (profile.sessionLimit != boost::none && profile.sessionLimit.get() > 0)
      {
         int userSessions = 0;
         for (const server_core::sessions::SessionInfo& info : activeSessions)
         {
            if (info.username == username)
               userSessions++;
         }
         int pendingSessions = static_cast<int>(s_pendingLaunchCount.count(username));

         // user's running sessions + other launching sessions + this attempt
         if (userSessions + pendingSessions + 1 > profile.sessionLimit.get())
         {
            // sessions limit has been hit
            Error error = systemError(boost::system::errc::operation_not_permitted,
                                    "The maximum amount of concurrent sessions (" +
                                       safe_convert::numberToString(profile.sessionLimit.get()) + ") "
                                       "for this user profile has been reached",
                                    ERROR_LOCATION);
            error.addProperty("profileError", "sessions");
            return error;
         }
      }

      *pSoftUserLimitReached = auth::handler::overlay::shouldShowUserLicenseWarning();

      s_pendingLaunchCount.insert(username);
   }
   END_LOCK_MUTEX

   return Success();
}

void getLauncherSessions(boost::function<void(std::vector<server_core::sessions::SessionInfo>)> onComplete,
                         const http::ErrorHandler& onError)
{
   server::job_launcher::getLauncherSessions("*", {"user", "pid", "tags", "submissionTime"}, {"Pending", "Running"},
    [=](const json::Array& jobs)
    {
       // each entry is  an active session (pending or running state)
       std::vector<server_core::sessions::SessionInfo> sessionInfos;
       for (json::Array::Iterator it = jobs.begin(); it != jobs.end(); ++it)
       {
          const json::Object& jobObj = (*it).getObject();
          rstudio::job_launcher::impls::JobPtr job;
          Error error = rstudio::job_launcher::impls::Job::fromJson(jobObj, &job, false);
          if (error)
          {
             onError(error);
             return;
          }

          server_core::sessions::SessionInfo info;

          // Not a session job
          if (job_launcher::getSessionIdFromJob(job, &info.sessionId))
             continue;

          info.username = job->user;
          info.workbench = job_launcher::getEditorFromJob(job);
          if (job->pid)
             info.pid = job->pid.get();
          else
             info.pid = -1;
          info.startTime = job->submissionTime;

          sessionInfos.push_back(info);
       }

       onComplete(sessionInfos);
    }, onError);
}

void getSessions(boost::function<void(std::vector<server_core::sessions::SessionInfo>)> onComplete,
                 const http::ErrorHandler& onError)
{
   if (useJobLauncher())
   {
      return getLauncherSessions(onComplete, onError);
   }
   else
   {
      std::vector<server_core::sessions::SessionInfo> activeSessions;
      Error error = server_core::sessions::getActiveSessions(&activeSessions);
      if (error)
      {
         onError(error);
         return;
      }

      onComplete(activeSessions);
   }
}

void getLauncherSessionLimit(const std::string& username,
                             boost::function<void(bool, bool)> onComplete,
                             const http::ErrorHandler& onError)
{
   int maxUsers = core::activation::users();
   int maxSessions = core::activation::sessions();
   using namespace user_profiles;
   UserProfile profile = profileForUser(username);
   if (maxSessions <= 0 && profile.sessionLimit == boost::none)
   {
      LOG_DEBUG_MESSAGE("Skipping session limit check for user: " + username + " no session limit in place (max users: " + std::to_string(maxUsers));

      // we're done - there is no license limit in place
      onComplete(false, false);
      return;
   }

   LOG_DEBUG_MESSAGE("Requesting jobs from job launcher to check session limit of: " + std::to_string(maxSessions) + " for user: " + username);
   getLauncherSessions(
    [=](const std::vector<server_core::sessions::SessionInfo>& sessionInfos)
    {
       bool softLimitReached = false;
       Error error = checkSessionLimit(sessionInfos, username, &softLimitReached);
       if (error)
       {
          LOG_ERROR(error);
          onError(error);
          return;
       }
       if (softLimitReached)
          LOG_DEBUG_MESSAGE("Soft limit reached - starting session for: " + username + " with: " + std::to_string(sessionInfos.size()) + " current sessions");
       else
          LOG_DEBUG_MESSAGE("Under session limit - starting session for: " + username + " with: " + std::to_string(sessionInfos.size()) + " current sessions");

       // done - there is a license limit in place, but this session is allowed to launch
       onComplete(true, softLimitReached);
    }, onError);
}

Error getSessionLimit(const std::string& username,
                      bool* pLicenseLimitedSession,
                      bool* pSoftLimitReached)
{
   *pLicenseLimitedSession = false;

   int maxUsers = core::activation::users();
   int maxSessions = core::activation::sessions();
   using namespace user_profiles;
   UserProfile profile = profileForUser(username);

   if (maxUsers > 0 || maxSessions > 0 || profile.sessionLimit != boost::none)
   {
      *pLicenseLimitedSession = true;

      std::vector<server_core::sessions::SessionInfo> activeSessions;

      Error error = server_core::sessions::getActiveSessions(&activeSessions);
      if (error)
         return error;

      error = checkSessionLimit(activeSessions, username, pSoftLimitReached);
      if (error)
         return error;
   }

   return Success();
}

void getUserLicensingLimits(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   getSessions(
    [=](const std::vector<server_core::sessions::SessionInfo>& sessions)
    {
       int maxUsers = core::activation::users();
       int maxSessions = core::activation::sessions();

       json::Object limits;
       limits["maxUsers"] = maxUsers;
       limits["maxSessions"] = maxSessions;
       limits["currentSessions"] = sessions.size();
       Error error;
       size_t activeUsers;
       std::tie(activeUsers, error) = auth::handler::overlay::getActiveUserCount();
       limits["currentUsers"] = activeUsers;
       if(error)
          LOG_ERROR(error);

       json::JsonRpcResponse response;
       response.setResult(limits);

       json::setJsonRpcResponse(response, &(pConnection->response()));
       pConnection->writeResponse();
    },
    [=](const Error& error)
    {
       json::JsonRpcResponse response;
       response.setError(error);

       json::setJsonRpcResponse(response, &(pConnection->response()));
       pConnection->writeResponse();
    });
}

void handleActiveSessions(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   getSessions(
    [=](const std::vector<server_core::sessions::SessionInfo>& sessions)
    {
       json::Object result;
       json::Array sessionsJson;
       for (server_core::sessions::SessionInfo session : sessions)
       {
          json::Object sessionJson;
          sessionJson["username"] = session.username;
          sessionJson["sessionId"] = session.sessionId;
          sessionJson["type"] = session.workbench;
          sessionJson["pid"] = session.pid;
          if (session.startTime != boost::posix_time::not_a_date_time)
             sessionJson["startTime"] = date_time::format(session.startTime, date_time::kIso8601Format);

          sessionsJson.push_back(sessionJson);
       }
 
       result["sessions"] = sessionsJson;

       json::JsonRpcResponse response;
       response.setResult(result);

       json::setJsonRpcResponse(response, &(pConnection->response()));
       pConnection->writeResponse();
    },
    [=](const Error& error)
    {
       json::JsonRpcResponse response;
       response.setError(error);

       json::setJsonRpcResponse(response, &(pConnection->response()));
       pConnection->writeResponse();
    });
}

void getNamedUsers(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::Array users = auth::handler::overlay::getLicensedUsers();

   json::JsonRpcResponse response;
   response.setResult(users);

   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

void getAllUsers(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::Array users = auth::handler::getAllUsers();

   json::JsonRpcResponse response;
   response.setResult(users);

   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

void doUserAction(boost::shared_ptr<core::http::AsyncConnection>& pConnection,
                  const boost::function<Error(boost::asio::io_context&, const std::string&, bool)>& func)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &pConnection->response());
      pConnection->writeResponse();
      return;
   }

   std::string username;
   bool force = false;
   error = json::readParams(request.params, &username, &force);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &pConnection->response());
      pConnection->writeResponse();
      return;
   }

   json::JsonRpcResponse response;
   json::Object result;

   error = func(server()->ioContext(), username, force);
   if (error)
   {
      LOG_ERROR(error);
      result["error"] = error.getProperty("description");
   }

   response.setResult(result);
   json::setJsonRpcResponse(response, &pConnection->response());
   pConnection->writeResponse();
}

void doAdminAction(boost::shared_ptr<core::http::AsyncConnection>& pConnection,
                   const boost::function<Error(boost::asio::io_context&, const std::string&, bool)>& func)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &pConnection->response());
      pConnection->writeResponse();
      return;
   }

   std::string username;
   bool isAdmin = false;
   error = json::readParams(request.params, &username, &isAdmin);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &pConnection->response());
      pConnection->writeResponse();
      return;
   }

   json::JsonRpcResponse response;
   json::Object result;

   error = func(server()->ioContext(), username, isAdmin);
   if (error)
   {
      LOG_ERROR(error);
      result["error"] = error.getProperty("description");
   }

   response.setResult(result);
   json::setJsonRpcResponse(response, &pConnection->response());
   pConnection->writeResponse();
}

void lockUser(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   doUserAction(pConnection, auth::handler::overlay::lockUser);
}

void unlockUser(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   doUserAction(pConnection, auth::handler::overlay::unlockUser);
}

void deleteUser(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   if (getServerBoolOption(kFeatureFlagUserDeletion)) {
      doUserAction(pConnection, auth::handler::overlay::deleteUser);
   } else {
      json::Object result;
      result["error"] = "Unsupported operation.";

      json::JsonRpcResponse response;
      response.setResult(result);
      json::setJsonRpcResponse(response, &pConnection->response());
      pConnection->writeResponse();
   }
}

void setAdmin(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   doAdminAction(pConnection, auth::handler::overlay::setAdmin);
}

void addUser(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   doAdminAction(pConnection, auth::handler::addUser);
}

void applyLicenseWarning(r_util::SessionLaunchProfile& profile)
{
   profile.config.environment.push_back({kRStudioSessionUserLicenseSoftLimitReached, "1"});
}

void getAllNodes(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::Array nodes = load_balancer::getAllNodes();
   json::JsonRpcResponse response;
   response.setResult(nodes);

   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

void stopNode(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // we have to run this asynchronously on a main server thread since the stopNode
   // code synchronously sends a distributed event - without post(), the call to stopNode
   // will hang because of some weird interactions with handler threads (the thread we
   // are currently in, servicing an RPC request) and executing io_context::run()
   boost::asio::post(server()->ioContext(), [pConnection]()
   {
      load_balancer::stopNode();

      json::JsonRpcResponse response;
      json::setJsonRpcResponse(response, &(pConnection->response()));
      pConnection->writeResponse();
   });
}

void resetCluster(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::Object cluster = load_balancer::resetCluster();
   json::JsonRpcResponse response;
   response.setResult(cluster);

   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

void deleteNode(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &pConnection->response());
      pConnection->writeResponse();
      return;
   }

   std::string nodeId;
   error = json::readParams(request.params, &nodeId);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &pConnection->response());
      pConnection->writeResponse();
      return;
   }

   error = load_balancer::deleteNode(nodeId);

   json::JsonRpcResponse response;
   json::Object result;
   if (error)
   {
      LOG_ERROR(error);
      result["error"] = error.getProperty("description").empty() ?
                        error.getMessage() : error.getProperty("description");
   }

   response.setResult(result);
   json::setJsonRpcResponse(response, &pConnection->response());
   pConnection->writeResponse();
}

Error enqueueSessionLaunch(
      boost::shared_ptr<secure_dictionary::SecureDictionary> ptrSecrets,
      UidType serverUserUid,
      boost::asio::io_context& ioContext,
      const r_util::SessionLaunchProfile& profile,
      const json::JsonRpcRequest& jsonRequest,
      const http::Request& request,
      const http::ResponseHandler& onLaunch,
      const http::ErrorHandler& onError)
{
   // This function is not always called to launch an rsession. It can be called to launch "rworkspaces" which
   // does not launch an editor. The profile.executablePath can be checked to determine which is occuring.

   r_util::SessionLaunchProfile modifiedProfile = profile;

   // short circuit - if we are in Job Launcher mode and this is a request to launch an actual session
   // use the jobLauncherSessionLaunch function to route this request through the Job Launcher
   if (useJobLauncher() && profile.executablePath.find("rsession") != std::string::npos)
   {
      boost::shared_ptr<http::Request> pRequest = boost::make_shared<http::Request>();
      pRequest->assign(request);

      getLauncherSessionLimit(profile.context.username,
       [&ioContext, modifiedProfile, jsonRequest, pRequest, onLaunch, onError]
       (bool licenseLimitedSession, bool softLimitReached) mutable
       {
          if (softLimitReached)
             applyLicenseWarning(modifiedProfile);

          Error error = jobLauncherSessionLaunch(ioContext, modifiedProfile, jsonRequest, *pRequest,
                                                 licenseLimitedSession, onLaunch, onError);
          if (error)
             onError(error);

       }, onError);

      // all asynchronous errors propogated through http error handler
      return Success();
   }

   // check to make sure the concurrent user/sessions count has not been exceeded
   // we only check this if we are launching an actual session process - other user
   // processes (like workspaces) do not count against the limit
   bool licenseLimitedSession = false;
   if (profile.executablePath.find("rsession") != std::string::npos)
   {
      bool softLimitReached = false;
      Error error = getSessionLimit(profile.context.username, &licenseLimitedSession, &softLimitReached);
      if (error)
         return error;

      if (softLimitReached)
         applyLicenseWarning(modifiedProfile);
   }

   // local session mode (no job launcher)
   // use the traditional launching mechanism
   std::string profileStr;
   Error error = writeSessionLaunchProfile(modifiedProfile, &profileStr);
   if (error)
   {
      // failed to write profile, but the user was marked as pending launch
      // so it needs to be cleared
      if (licenseLimitedSession)
         removePendingLaunch(profile.context.username);

      return error;
   }

   // Wrap the response handler function objects so we can perform metrics after the async launch completes
   http::ResponseHandler onLaunchDoMetrics = [onLaunch, licenseLimitedSession, profile](const rstudio::core::http::Response& response)
   {
      if (onLaunch)
      { 
         onLaunch(response);
      }
      else
      {
         handleLaunchResponse(licenseLimitedSession, profile.context.username, response);
      }

      if (response.statusCode() == 200 && profile.executablePath.find("rsession") != std::string::npos)
      {
         // Report metrics
         namespace ah = auth::handler;
         boost::shared_ptr<ah::UserSession> userSession = ah::UserSession::getOrCreateUserSession(profile.context.username);
         if (userSession)
         {
            std::string guid(userSession->guid());
            metrics::sessionLaunch(metrics::kEditorRStudio, guid);
         }
         else
         {
            LOG_ERROR_MESSAGE( "Unable to create user session for: '" + profile.context.username + "' No statistics recorded for session launch.");
         }
      }
   };

   // emit launch request
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(ioContext, 
         launcherSocketPath(),
         false, // log to stderr
         serverUserUid));
   http::Request& req = pClient->request();
   req.setMethod("POST"); 
   req.setUri(kLaunchEndpoint);
   req.setBody(profileStr);
   req.addHeader(http::Header(kLauncherSharedSecretHeader, 
            ptrSecrets->get(kLauncherSharedSecretEnvVar)));
   pClient->execute(boost::bind(onLaunchDoMetrics, _1),
                    onError ? onError :
                              boost::bind(handleLaunchError, licenseLimitedSession, profile.context.username, _1));

   return Success();
}

} // anonymous namespace

std::vector<std::string> getJobLauncherArgs(const job_launcher::LaunchParameters& launchParams)
{
   // IDE sessions can only start a PAM session if password forwarding is
   // enabled. For local clusters, the job launcher starts PAM with privs before rserver-launcher
   // so not passing the pam args to the session here.
   const bool usePam = usePamSessions() &&
      server::getServerBoolOption(kAuthPamSessionsUsePassword) && !job_launcher::rpc::isLocalClusterName(launchParams.cluster());

   std::vector<std::string> args = getLauncherArgs(usePam);

   // job launcher mode uses rserver-launcher in "stdin" mode
   // this causes the executable to receive its command from stdin instead of reading from a socket
   // this is done so that rserver-launcher can set up the session executable
   // on the host picked by the job launcher
   args.push_back("--" kLauncherStdinMode);

   std::string callbackAddress = server::options().getOverlayOption(kLauncherSessionsCallbackAddress);

   if (!callbackAddress.empty())
   {
      // rserver-launcher will call back to the server when an encrypted password is present in the profile
      // Give both the rserver-launcher and rsession the address to call back to rserver
      args.push_back("--" kRServerAddress);
      args.push_back(callbackAddress);
      args.push_back("--" kRServerTcpPort);
      args.push_back(server::options().wwwPort());
      args.push_back("--" kRServerVerifySslCerts);
      args.push_back(server::options().getOverlayOption(kLauncherSessionsCallbackVerifySslCerts));
      args.push_back("--" kRServerConnectionTimeout);
      args.push_back(server::options().getOverlayOption(kLauncherSessionsCallbackTimeout));
   }
   return args;
}

Error initialize()
{
   // generate a unique secret for the launcher
   boost::shared_ptr<secure_dictionary::SecureDictionary> ptrSecrets =
      boost::make_shared<secure_dictionary::SecureDictionary>();
   ptrSecrets->allocate();
   ptrSecrets->set(kLauncherSharedSecretEnvVar,
                   core::system::generateUuid());

   // look up the user ID for the server user (we expect the socket to be
   // owned by this user)
   core::system::User serverUser;
   Error error = core::system::User::getUserFromIdentifier(options().serverUser(), serverUser);
   if (error)
      return error;

   // install a custom handler for session launching
   sessionManager().setSessionLaunchFunction(
            boost::bind(enqueueSessionLaunch, ptrSecrets, serverUser.getUserId(), _1, _2, _3, _4, _5, _6));

   std::vector<std::string> args = getLauncherArgs(usePamSessions());

   // environment
   core::system::Options environment;
   environment.push_back(std::make_pair(
                              kMonitorSharedSecretEnvVar,
                              server::options().monitorSharedSecret()));
   environment.push_back(std::make_pair(
                              kLauncherSharedSecretEnvVar,
                              ptrSecrets->get(kLauncherSharedSecretEnvVar)));
   environment.push_back(std::make_pair(
                              kRStudioMinimumUserId,
                              safe_convert::numberToString(server::options().authMinimumUserId())));
   environment.push_back(std::make_pair(
                              kLauncherSocketPathEnvVar,
                              launcherSocketPath().getAbsolutePath()));
   environment.push_back(std::make_pair(
                              kServerRpcSecretEnvVar,
                              core::socket_rpc::secret()));
   environment.push_back(std::make_pair(
                              kServerRpcSocketPathEnvVar,
                              serverRpcSocketPath().getAbsolutePath()));
   if (getServerBoolOption(kServerRVersionsMultiple))
   {
      environment.push_back(std::make_pair(
                              kRStudioRVersionsPath,
                              server::getServerPathOption(kRVersionsPath)
                                                          .getAbsolutePath()));
   }

   if (!usePamSessions())
   {
      // if we are not using PAM sessions, we need to copy over the PATH variable
      // this is important for sessions, where things like the terminal depend on some sort
      // of path to find bash
      //
      // normally this would be picked up when logging into PAM, but since PAM won't be used
      // we will take the PATH of this currently running process as a fallback
      // this is the same mechanism that used to be used in ServerSessionManager::launchAndTrackSession
      environment.push_back(std::make_pair("PATH", core::system::getenv("PATH")));
   }

   // forward XDG env vars so that the session launcher has the same state view as the
   // sessions themselves
   core::system::xdg::forwardXdgEnvVars(&environment);

   // forward the encryption version environment variables
   core::system::crypto::encryption::forwardEncryptionEnvVars(&environment);

   // forward logging env vars if set so session logging is configured as desired
   log::forwardLogOptionsEnvVars(&environment);

   // register the launcher executable with the process monitor
   processMonitor().registerProcess(
     getServerPathOption(kLauncherPath),
     args,
     environment,
     true);

   // uri handler for getting latest license limits - we cannot simply
   // pass the values to external applications on start because they can change
   // for example, if a licensing server is used the license state may not yet
   // even be initialized
   session_rpc::addHandler("/user-licensing-limits",
                           boost::bind(getUserLicensingLimits, _2));

   // uri handler for getting current named users and their license state
   session_rpc::addHandler("/licensed-users",
                           boost::bind(getNamedUsers, _2));

   // uri handler for getting all users, regardless of whether or not
   // named user licensing is in place
   session_rpc::addHandler("/all-users",
                           boost::bind(getAllUsers, _2));

   // uri handler for admin to get all active sessions
   session_rpc::addHandler("/active-sessions",
                           boost::bind(handleActiveSessions, _2));

   // uri handlers for locking and unlock named users
   session_rpc::addHandler("/lock-user",
                           boost::bind(lockUser, _2),
                           false);
   session_rpc::addHandler("/unlock-user",
                           boost::bind(unlockUser, _2),
                           false);

   // uri handler for adding a new user - used to allow admins to add a user
   // ahead of them actually signing in
   session_rpc::addHandler("/add-user",
                           boost::bind(addUser, _2),
                           false);

   // uri handler for deleting a user
   session_rpc::addHandler("/delete-user",
                        boost::bind(deleteUser, _2),
                        false);

   // uri handler for setting admin status of existing user - this lets other admins
   // ensure that the user does not have to be part of the admin group in order
   // to use the admin panel
   session_rpc::addHandler("/set-admin",
                           boost::bind(setAdmin, _2),
                           false);

   // uri handler for getting the database status of all load balancer nodes
   session_rpc::addHandler("/all-nodes",
                           boost::bind(getAllNodes, _2));

   // uri handler for getting the node status by querying the node status endpoint
   session_rpc::addHandler("/node-status",
                           boost::bind(load_balancer::handleStatusJsonRequest, _2));

   // uri handler for stopping the current load balance node
   session_rpc::addHandler("/stop-node",
                           boost::bind(stopNode, _2),
                           false);

   // uri handler for reseting the load balance cluster settings
   session_rpc::addHandler("/reset-cluster",
                           boost::bind(resetCluster, _2));

   // uri handler for removing a node
   session_rpc::addHandler("/delete-node",
                           boost::bind(deleteNode, _2));
   return Success();
}

} // namespace launcher
} // namespace server
} // namespace rstudio

